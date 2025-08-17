/**
 * @file can_core.h
 * @author Philo9100
 * @date 2025-07-21
 * @brief CAN驱动程序的核心层内部数据结构与接口定义
 *
 * @copyright Copyright (c) 2025
 *
 * 该文件定义了驱动核心逻辑所需的所有内部数据结构。
 * 这些结构对上层应用是透明的。
 * This file defines all internal data structures required for the driver core logic.
 * These structures are transparent to the upper application layer.
 */

#pragma once

#include "can_if.h"
#include "can_hal_if.h"
#include "can_user_config.h"

/*===========================================================================*/
/* 核心层内部数据结构定义                                                      */
/* Core Layer Internal Data Structure Definitions                            */
/*===========================================================================*/

/**
 * @brief 驱动内部状态机枚举
 * Internal state machine enumeration for the driver.
 */
typedef enum {
    CAN_STATE_UNINITIALIZED,    /**< 未初始化 / Uninitialized */
    CAN_STATE_READY,            /**< 就绪状态，可正常收发 / Ready for normal operation */
    CAN_STATE_SLEEPING,         /**< 睡眠状态 (为未来扩展预留) / Sleep state (reserved for future extension) */
    CAN_STATE_BUS_OFF,          /**< 总线关闭状态，硬件自动脱离总线 / Bus-Off state, hardware is off the bus */
} can_state_t;

/**
 * @brief 订阅条目结构体
 * Structure for a single subscription entry.
 */
typedef struct {
    uint32_t id;                /**< 订阅的CAN ID / Subscribed CAN ID */
    can_sub_callback_t callback;/**< 对应的回调函数 / Corresponding callback function */
    void* context;              /**< 用户上下文指针 / User context pointer */
} can_subscription_t;

/**
 * @brief 消息池结构体 (用于零拷贝)
 * Message pool structure (for zero-copy).
 */
typedef struct {
    can_msg_t pool[CAN_MSG_POOL_SIZE]; /**< 消息对象数组 / Array of message objects */
    // 使用位掩码跟踪池中每个对象的使用情况，比bool数组更高效、更原子化
    // Using a bitmask to track the usage of each object in the pool is more efficient and atomic than a boolean array.
    volatile uint32_t usage_mask;
} can_msg_pool_t;

/**
 * @brief 软件发送队列结构体 (环形缓冲区)
 * Software transmit queue structure (ring buffer).
 */
typedef struct {
    // 队列中存放的是指向消息池中对象的指针
    // The queue stores pointers to objects in the message pool.
    can_msg_t* queue[CAN_TX_QUEUE_SIZE];
    volatile uint16_t head; /**< 队列头，下一个要写入的位置 / Queue head, next position to write */
    volatile uint16_t tail; /**< 队列尾，下一个要读取的位置 / Queue tail, next position to read */
} can_tx_queue_t;

/**
 * @brief 驱动实例的配置结构体 (用于依赖注入)
 * Configuration structure for a driver instance (for dependency injection).
 */
typedef struct {
    // 指向底层硬件句柄的指针，如 &hcan1
    // Pointer to the low-level hardware handle, e.g., &hcan1.
    void* low_level_handle;
    // 指向硬件抽象层接口实现的指针
    // Pointer to the hardware abstraction layer interface implementation.
    const can_hal_interface_t* hal_if;
} can_config_t;

/**
 * @brief CAN驱动实例的主结构体 (驱动句柄)
 * @note  这是整个驱动的核心，它聚合了所有状态、数据和配置。
 * This is the core of the entire driver, aggregating all states, data, and configurations.
 */
typedef struct can_driver_s {
    // --- 配置 (在init函数中由应用层注入) ---
    const can_config_t* config;

    // --- 状态管理 ---
    volatile can_state_t state;     /**< 驱动的当前内部状态 / Current internal state of the driver */
    can_status_t last_status;       /**< 上一次向用户报告的总线状态 / Last bus status reported to the user */

    // --- 核心数据结构 ---
    can_msg_pool_t msg_pool;        /**< 零拷贝消息池 / Zero-copy message pool */
    can_tx_queue_t tx_queue;        /**< 软件发送队列 / Software transmit queue */
    can_subscription_t subscriptions[CAN_MAX_SUBSCRIPTIONS]; /**< 订阅列表 / Subscription list */
    uint8_t sub_count;              /**< 当前的订阅数量 / Current number of subscriptions */

    // --- 回调函数指针 ---
    can_status_callback_t status_callback; /**< 状态变化回调 / Status change callback */
    void* status_context;                  /**< 状态回调的上下文 / Context for status callback */

    // --- 运行时数据 ---
    // 跟踪正在硬件邮箱中发送的消息，以便在发送完成后正确释放回池中
    // Tracks messages currently in flight in hardware mailboxes to release them back to the pool upon completion.
    can_msg_t* tx_msgs_in_flight[3];
    bool is_initialized;            /**< 驱动是否已初始化标志 / Flag indicating if the driver is initialized */

} can_driver_s;


/*===========================================================================*/
/* 核心层暴露给HAL层的回调函数                    */
/* Core Layer Callbacks Exposed to HAL Layer       */
/*===========================================================================*/

/**
 * @brief 处理硬件接收中断的核心层函数
 * @note  此函数应在底层的接收中断服务程序(ISR)中被调用。
 * This function should be called from the low-level receive ISR.
 * @param handle 对应的驱动句柄 / The corresponding driver handle
 * @param msg 指向从硬件FIFO中读取到的消息 / Pointer to the message read from the hardware FIFO
 */
void can_core_handle_rx_isr(can_handle_t handle, can_msg_t* msg);

/**
 * @brief 处理硬件发送完成中断的核心层函数
 * @note  此函数应在底层的发送邮箱空闲中断服务程序(ISR)中被调用。
 * This function should be called from the low-level transmit mailbox empty ISR.
 * @param handle 对应的驱动句柄 / The corresponding driver handle
 * @param mailbox_index 完成发送的硬件邮箱索引 (0, 1, 或 2) / Index of the hardware mailbox that completed transmission (0, 1, or 2)
 */
void can_core_handle_tx_complete_isr(can_handle_t handle, uint8_t mailbox_index);

/**
 * @brief 处理硬件错误中断的核心层函数
 * @note  此函数应在底层的错误或状态变化中断服务程序(ISR)中被调用。
 * This function should be in called from the low-level error or status change ISR.
 * @param handle 对应的驱动句柄 / The corresponding driver handle
 */
void can_core_handle_error_isr(can_handle_t handle);
