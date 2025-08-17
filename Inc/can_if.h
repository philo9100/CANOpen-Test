/**
 * @file can_if.h
 * @author Philo9100
 * @date 2025-07-21
 * @brief CAN驱动程序的公共接口层 (API)
 *
 * @copyright Copyright (c) 2025
 *
 * 这是应用层唯一需要包含的头文件，它定义了所有与驱动交互所需的数据结构和函数。
 * The only header file that needs to be included by the application layer.
 * It defines all the data structures and functions required to interact with the driver.
 */

#pragma once

// 包含标准的整数、大小和布尔类型定义
// Include standard integer, size, and boolean type definitions
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/*===========================================================================*/
/* 公共数据类型定义                                                            */
/* Public Data Type Definitions                                              */
/*===========================================================================*/

/**
 * @brief CAN消息对象结构体
 * CAN message object structure
 */
typedef struct {
    uint32_t id;          /**< CAN ID (11位标准帧或29位扩展帧) / CAN ID (11-bit standard or 29-bit extended) */
    uint8_t  data[8];     /**< 数据负载 / Data payload */
    uint8_t  len;         /**< 数据长度 (0-8) / Data length (0-8) */
    bool     is_extended; /**< 是否为扩展帧ID / Flag for extended ID */
} can_msg_t;

/**
 * @brief CAN驱动句柄 (Opaque Pointer)
 * @note  应用层只需持有此类型的指针，无需关心其内部结构。
 * The application layer only needs to hold a pointer of this type
 * without needing to know its internal structure.
 */
typedef struct can_driver_s* can_handle_t;

/**
 * @brief CAN总线状态枚举
 * CAN bus status enumeration
 */
typedef enum {
    CAN_STATUS_OK,            /**< 状态正常 / OK */
    CAN_STATUS_ERROR_PASSIVE, /**< 错误被动状态 / Error Passive */
    CAN_STATUS_BUS_OFF,       /**< 总线关闭状态 / Bus-Off */
} can_status_t;

/**
 * @brief 消息订阅回调函数指针类型
 * Function pointer type for message subscription callbacks
 * @param msg 指向接收到的消息对象的指针 (只读) / Pointer to the received message object (read-only)
 * @param context 用户在订阅时传入的上下文指针 / User context pointer passed during subscription
 */
typedef void (*can_sub_callback_t)(const can_msg_t* msg, void* context);

/**
 * @brief 驱动状态变化回调函数指针类型
 * Function pointer type for driver status change callbacks
 * @param handle 触发回调的驱动句柄 / The driver handle that triggered the callback
 * @param status 当前的驱动/总线状态 / The current driver/bus status
 * @param context 用户在注册时传入的上下文指针 / User context pointer passed during registration
 */
typedef void (*can_status_callback_t)(can_handle_t handle, can_status_t status, void* context);


/*===========================================================================*/
/* 公共API函数                                                                */
/* Public API Functions                                                      */
/*===========================================================================*/

/**
 * @brief 初始化一个CAN驱动实例
 * @note  此函数必须在所有其他CAN API函数之前被调用。
 * This function must be called before any other CAN API functions.
 * @param handle 指向要初始化的驱动实例的句柄 / Handle to the driver instance to be initialized
 * @return true 初始化成功 / true if initialization is successful
 * @return false 初始化失败 / false if initialization fails
 */
bool can_init(can_handle_t handle);

/**
 * @brief 反初始化一个CAN驱动实例，释放资源
 * Deinitializes a CAN driver instance, releasing resources.
 * @param handle 驱动句柄 / Driver handle
 */
void can_deinit(can_handle_t handle);

/**
 * @brief 驱动的主处理函数
 * @note  此函数应在主循环(while(1))中被周期性地调用。
 * 它负责处理发送队列和状态机更新。
 * This function should be called periodically in the main loop (while(1)).
 * It handles the transmission queue and state machine updates.
 * @param handle 驱动句柄 / Driver handle
 */
void can_process(can_handle_t handle);

/**
 * @brief 订阅一个特定的CAN ID
 * Subscribe to a specific CAN ID.
 * @param handle 驱动句柄 / Driver handle
 * @param id 要订阅的CAN ID / The CAN ID to subscribe to
 * @param callback 接收到该ID消息时的回调函数 / Callback function for received messages with this ID
 * @param context 传递给回调函数的上下文指针 / Context pointer to be passed to the callback
 * @return true 订阅成功 / true if subscription is successful
 * @return false 订阅失败 (例如，订阅列表已满) / false if subscription fails (e.g., subscription list is full)
 */
bool can_subscribe(can_handle_t handle, uint32_t id, can_sub_callback_t callback, void* context);

/**
 * @brief 从驱动的消息池中分配一个用于发送的消息对象 (零拷贝)
 * @note  应用层在成功调用can_publish()后将失去对该对象的所有权。
 * 如果publish失败，或不再需要发送，必须调用can_free_msg()来释放它。
 * The application layer loses ownership of the object after a successful call to can_publish().
 * If publish fails or the message is no longer needed, can_free_msg() must be called to release it.
 * @param handle 驱动句柄 / Driver handle
 * @return can_msg_t* 指向消息对象的指针，如果分配失败(池已满)则返回NULL
 * Pointer to the message object, or NULL if allocation fails (pool is full)
 */
can_msg_t* can_alloc_msg(can_handle_t handle);

/**
 * @brief 释放一个之前分配但未发送的消息对象回消息池 (零拷贝)
 * Releases a previously allocated but unsent message object back to the message pool (zero-copy).
 * @param handle 驱动句柄 / Driver handle
 * @param msg 要释放的消息对象指针 / Pointer to the message object to be released
 */
void can_free_msg(can_handle_t handle, can_msg_t* msg);

/**
 * @brief 发布(发送)一个消息对象
 * @note  此函数是非阻塞的。它会尝试将消息放入硬件邮箱，如果邮箱满，则放入软件队列。
 * This function is non-blocking. It will try to place the message in a hardware mailbox,
 * and if full, will place it in the software queue.
 * @param handle 驱动句柄 / Driver handle
 * @param msg 通过can_alloc_msg()分配并填充好的消息对象 / The message object allocated by can_alloc_msg() and filled with data
 * @return true 成功将消息放入发送流程 (硬件邮箱或软件队列) / true if the message is successfully placed in the transmission flow
 * @return false 发送失败 (例如，软件队列已满) / false if sending fails (e.g., software queue is full)
 */
bool can_publish(can_handle_t handle, can_msg_t* msg);

/**
 * @brief 注册一个状态变化回调函数
 * Register a status change callback function.
 * @param handle 驱动句柄 / Driver handle
 * @param callback 状态发生变化时要调用的函数 / The function to call when the status changes
 * @param context 传递给回调函数的上下文指针 / Context pointer to be passed to the callback
 */
void can_register_status_callback(can_handle_t handle, can_status_callback_t callback, void* context);
