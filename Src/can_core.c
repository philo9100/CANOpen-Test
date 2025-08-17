/**
 * @file can_core.c
 * @author Philo9100
 * @date 2025-07-21
 * @brief CAN驱动程序的核心逻辑实现
 *
 * @copyright Copyright (c) 2025
 *
 * 本文件实现了驱动的所有硬件无关的核心逻辑，包括：
 * - 零拷贝消息池的分配与释放
 * - 线程安全的软件发送队列
 * - 发布/订阅模式的消息分发
 * - 驱动状态机管理
 * - 公共API函数的具体实现
 * This file implements all hardware-independent core logic of the driver, including:
 * - Allocation and release for the zero-copy message pool
 * - Thread-safe software transmit queue
 * - Publish/subscribe message dispatching
 * - Driver state machine management
 * - Concrete implementation of public API functions
 */

#include "can_core.h"
#include <string.h> // for memset
#include <stdbool.h> // for bool type

/*===========================================================================*/
/* 内部宏定义                                                                 */
/* Internal Macro Definitions                                                */
/*===========================================================================*/

/**
 * @brief 临界区保护宏 (重要!)
 * @note  在操作队列、消息池等共享资源时，必须防止被中断打断。
 * 对于裸机系统，最简单的方法是开关全局中断。
 * 在RTOS环境下，应替换为更高效的互斥锁或任务级临界区API。
 * Critical section protection macros (IMPORTANT!).
 * When operating on shared resources like queues and message pools, it is
 * essential to prevent interruption. For bare-metal systems, the simplest
 * method is to disable/enable global interrupts. In an RTOS environment,
 * this should be replaced with more efficient mutexes or task-level critical section APIs.
 */
// 这是一个弱定义，用户可以在其他地方提供自己的强定义来覆盖它
__attribute__((weak)) void can_enter_critical(void) { __disable_irq(); }
__attribute__((weak)) void can_exit_critical(void) { __enable_irq(); }


/*===========================================================================*/
/* 内部辅助函数 (静态函数)                                                     */
/* Internal Helper Functions (Static Functions)                              */
/*===========================================================================*/

/**
 * @brief 从消息池中分配一个消息对象
 * @param handle 驱动句柄
 * @return can_msg_t* 分配成功返回对象指针，失败返回NULL
 */
static can_msg_t* msg_pool_alloc(can_handle_t handle) {
    can_msg_t* msg = NULL;

    can_enter_critical();
    for (int i = 0; i < CAN_MSG_POOL_SIZE; ++i) {
        // 检查位掩码中对应的位是否为0 (空闲)
        if (!((handle->msg_pool.usage_mask >> i) & 1U)) {
            // 将该位置1，标记为已使用
            handle->msg_pool.usage_mask |= (1U << i);
            msg = &handle->msg_pool.pool[i];
            break;
        }
    }
    can_exit_critical();

    return msg;
}

/**
 * @brief 将一个消息对象释放回消息池
 * @param handle 驱动句柄
 * @param msg 要释放的对象指针
 */
static void msg_pool_free(can_handle_t handle, can_msg_t* msg) {
    // 通过指针减法，高效地计算出对象在池中的索引
    ptrdiff_t index = msg - handle->msg_pool.pool;

    // 确保指针属于我们的池，防止野指针破坏
    if (index >= 0 && index < CAN_MSG_POOL_SIZE) {
        can_enter_critical();
        // 将对应的位清0，标记为空闲
        handle->msg_pool.usage_mask &= ~(1U << index);
        can_exit_critical();
    }
}

/**
 * @brief 将一个消息推入发送队列 (队尾)
 * @param handle 驱动句柄
 * @param msg 要入队的消息指针
 * @return true 成功
 * @return false 队列已满
 */
static bool tx_queue_push(can_handle_t handle, can_msg_t* msg) {
    bool success = false;
    uint16_t next_head;

    can_enter_critical();
    next_head = (handle->tx_queue.head + 1) % CAN_TX_QUEUE_SIZE;
    if (next_head != handle->tx_queue.tail) { // 检查队列是否已满
        handle->tx_queue.queue[handle->tx_queue.head] = msg;
        handle->tx_queue.head = next_head;
        success = true;
    }
    can_exit_critical();

    return success;
}

/**
 * @brief 从发送队列中弹出一个消息 (队头)
 * @param handle 驱动句柄
 * @return can_msg_t* 成功返回消息指针，队列为空则返回NULL
 */
static can_msg_t* tx_queue_pop(can_handle_t handle) {
    can_msg_t* msg = NULL;

    can_enter_critical();
    if (handle->tx_queue.tail != handle->tx_queue.head) { // 检查队列是否为空
        msg = handle->tx_queue.queue[handle->tx_queue.tail];
        handle->tx_queue.tail = (handle->tx_queue.tail + 1) % CAN_TX_QUEUE_SIZE;
    }
    can_exit_critical();

    return msg;
}

/**
 * @brief 将接收到的消息分发给所有匹配的订阅者
 * @param handle 驱动句柄
 * @param msg 接收到的消息
 */
static void dispatch_message(can_handle_t handle, const can_msg_t* msg) {
    for (uint8_t i = 0; i < handle->sub_count; ++i) {
        // 简单ID匹配，未来可扩展为掩码匹配
        if (handle->subscriptions[i].id == msg->id) {
            // 调用订阅者注册的回调函数
            if(handle->subscriptions[i].callback != NULL) {
                handle->subscriptions[i].callback(msg, handle->subscriptions[i].context);
            }
        }
    }
}

/**
 * @brief 更新驱动的状态机，并在状态变化时通知应用层
 * @param handle 驱动句柄
 */
static void update_state_machine(can_handle_t handle) {
    can_status_t current_status;
    handle->config->hal_if->get_error_state(handle, &current_status);

    if (current_status != handle->last_status) {
        handle->last_status = current_status;

        if (current_status == CAN_STATUS_BUS_OFF) {
            handle->state = CAN_STATE_BUS_OFF;
        } else {
            // 从BusOff恢复或进入ErrorPassive
            handle->state = CAN_STATE_READY;
        }

        // 如果应用层注册了状态回调，则调用它
        if (handle->status_callback != NULL) {
            handle->status_callback(handle, current_status, handle->status_context);
        }
    }
}

/*===========================================================================*/
/* 公共API函数的实现                                                          */
/* Implementation of Public API Functions                                    */
/*===========================================================================*/

bool can_init(can_handle_t handle) {
    CAN_ASSERT(handle != NULL && handle->config != NULL && handle->config->hal_if != NULL);

    // 使用memset安全地将所有内部数据结构清零
    memset(&handle->msg_pool, 0, sizeof(handle->msg_pool));
    memset(&handle->tx_queue, 0, sizeof(handle->tx_queue));
    memset(handle->subscriptions, 0, sizeof(handle->subscriptions));
    handle->sub_count = 0;
    memset(handle->tx_msgs_in_flight, 0, sizeof(handle->tx_msgs_in_flight));

    handle->status_callback = NULL;
    handle->status_context = NULL;
    handle->is_initialized = false;
    handle->state = CAN_STATE_UNINITIALIZED;

    // 调用硬件抽象层进行底层初始化
    if (!handle->config->hal_if->init(handle)) {
        return false;
    }

    // 启动CAN外设
    if (!handle->config->hal_if->start(handle)) {
        return false;
    }

    handle->state = CAN_STATE_READY;
    handle->last_status = CAN_STATUS_OK;
    handle->is_initialized = true;
    return true;
}

void can_deinit(can_handle_t handle) {
    CAN_ASSERT(handle != NULL && handle->is_initialized);
    handle->config->hal_if->stop(handle);
    handle->config->hal_if->deinit(handle);
    handle->is_initialized = false;
    handle->state = CAN_STATE_UNINITIALIZED;
}

void can_process(can_handle_t handle) {
    CAN_ASSERT(handle != NULL && handle->is_initialized);

    // 如果驱动处于BusOff状态，则不进行任何操作，等待应用层或硬件自动恢复
    if (handle->state == CAN_STATE_BUS_OFF) {
        // 可以在这里增加BusOff恢复逻辑的尝试次数和超时等
        return;
    }

    // 检查并更新错误状态
    update_state_machine(handle);

    // 尝试从软件队列中取出一个消息并发送
    can_msg_t* msg_to_send = tx_queue_pop(handle);
    if (msg_to_send != NULL) {
        uint8_t mailbox_idx = handle->config->hal_if->write_to_mailbox(handle, msg_to_send);
        if (mailbox_idx > 0 && mailbox_idx <= 3) {
            // 发送成功，记录下哪个消息在哪个邮箱中飞行
            handle->tx_msgs_in_flight[mailbox_idx - 1] = msg_to_send;
        } else {
            // 发送失败 (硬件邮箱可能瞬间被更高优先级的任务占用)
            // 将消息放回队列头部，等待下一次轮询
            can_enter_critical();
            handle->tx_queue.tail = (handle->tx_queue.tail - 1 + CAN_TX_QUEUE_SIZE) % CAN_TX_QUEUE_SIZE;
            can_exit_critical();
        }
    }
}

bool can_subscribe(can_handle_t handle, uint32_t id, can_sub_callback_t callback, void* context) {
    CAN_ASSERT(handle != NULL && handle->is_initialized && callback != NULL);

    if (handle->sub_count >= CAN_MAX_SUBSCRIPTIONS) {
        return false; // 订阅列表已满
    }

    // 专家级技巧：这里应调用HAL接口配置硬件过滤器。
    // 为简化，我们假设一个订阅对应一个过滤器组。
    // bool filter_ok = handle->config->hal_if->config_filter(handle, handle->sub_count, id, 0xFFFFFFFF);
    // if (!filter_ok) { return false; }

    handle->subscriptions[handle->sub_count].id = id;
    handle->subscriptions[handle->sub_count].callback = callback;
    handle->subscriptions[handle->sub_count].context = context;
    handle->sub_count++;
    return true;
}

can_msg_t* can_alloc_msg(can_handle_t handle) {
    CAN_ASSERT(handle != NULL && handle->is_initialized);
    return msg_pool_alloc(handle);
}

void can_free_msg(can_handle_t handle, can_msg_t* msg) {
    CAN_ASSERT(handle != NULL && handle->is_initialized && msg != NULL);
    msg_pool_free(handle, msg);
}

bool can_publish(can_handle_t handle, can_msg_t* msg) {
    CAN_ASSERT(handle != NULL && handle->is_initialized && msg != NULL);
    if (handle->state != CAN_STATE_READY) {
        // 在非就绪状态下不允许发送
        return false;
    }

    // 智能调度：优先尝试直接写入硬件发送邮箱
    uint8_t mailbox_idx = handle->config->hal_if->write_to_mailbox(handle, msg);
    if (mailbox_idx > 0 && mailbox_idx <= 3) {
        // 发送成功，记录飞行消息
        handle->tx_msgs_in_flight[mailbox_idx - 1] = msg;
        return true;
    }

    // 硬件邮箱忙，尝试放入软件队列
    if (tx_queue_push(handle, msg)) {
        return true;
    }

    // 软件队列也满了，发送失败
    return false;
}

void can_register_status_callback(can_handle_t handle, can_status_callback_t callback, void* context) {
    CAN_ASSERT(handle != NULL && handle->is_initialized);
    handle->status_callback = callback;
    handle->status_context = context;
}


/*===========================================================================*/
/* 核心层暴露给HAL层的回调函数                                                 */
/* Core Layer Callbacks Exposed to HAL Layer                                 */
/*===========================================================================*/

void can_core_handle_rx_isr(can_handle_t handle, can_msg_t* msg) {
    // 收到消息后，直接进行分发
    dispatch_message(handle, msg);
}

void can_core_handle_tx_complete_isr(can_handle_t handle, uint8_t mailbox_index) {
    // 邮箱索引从0开始
    CAN_ASSERT(mailbox_index < 3);

    // 获取发送完成的消息指针
    can_msg_t* sent_msg = handle->tx_msgs_in_flight[mailbox_index];
    if (sent_msg != NULL) {
        // 将其释放回消息池
        msg_pool_free(handle, sent_msg);
        // 清除飞行记录
        handle->tx_msgs_in_flight[mailbox_index] = NULL;
    }
}

void can_core_handle_error_isr(can_handle_t handle) {
    // 错误中断发生，立即检查并更新状态机
    update_state_machine(handle);
}
