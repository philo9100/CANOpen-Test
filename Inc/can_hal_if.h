/**
 * @file can_hal_if.h
 * @author Philo9100
 * @date 2025-07-21
 * @brief CAN驱动程序的硬件抽象层(HAL)接口定义
 *
 * @copyright Copyright (c) 2025
 *
 * 该文件定义了一套标准的硬件操作函数接口。
 * 驱动核心层通过这些接口与具体的硬件解耦。
 * 任何被支持的硬件平台都必须提供一个实现了这些接口的函数集。
 * This file defines a standard set of hardware operation function interfaces.
 * The driver core layer is decoupled from specific hardware through these interfaces.
 * Any supported hardware platform must provide a set of functions that implement these interfaces.
 */

#pragma once

#include "can_if.h" // 包含公共数据类型定义

// 前向声明驱动句柄结构体，以避免头文件循环依赖
// Forward declare the driver handle structure to avoid circular header dependencies.
struct can_driver_s;

/**
 * @brief 硬件抽象层接口函数指针结构体
 * @note  这是一个“契约”，定义了驱动核心层可以对底层硬件进行的所有操作。
 * This is a "contract" that defines all the operations the driver core
 * can perform on the underlying hardware.
 */
typedef struct {
    /**
     * @brief 初始化底层CAN外设硬件
     * @param handle 指向驱动实例的句柄 / Handle to the driver instance
     * @return true 成功 / true on success
     */
    bool (*init)(struct can_driver_s* handle);

    /**
     * @brief 反初始化底层CAN外设硬件
     * @param handle 驱动句柄 / Driver handle
     */
    void (*deinit)(struct can_driver_s* handle);

    /**
     * @brief 启动CAN外设，使其开始参与总线活动
     * @param handle 驱动句柄 / Driver handle
     * @return true 成功 / true on success
     */
    bool (*start)(struct can_driver_s* handle);

    /**
     * @brief 停止CAN外设
     * @param handle 驱动句柄 / Driver handle
     */
    void (*stop)(struct can_driver_s* handle);

    /**
     * @brief 尝试将一个CAN消息写入硬件发送邮箱
     * @param handle 驱动句柄 / Driver handle
     * @param msg 指向待发送消息的指针 / Pointer to the message to be sent
     * @return uint8_t 如果发送成功，返回使用的硬件邮箱索引(1, 2, 或 3)；如果失败(如邮箱满)，返回0。
     * Returns the hardware mailbox index used (1, 2, or 3) on success; returns 0 on failure (e.g., mailboxes full).
     */
    uint8_t (*write_to_mailbox)(struct can_driver_s* handle, const can_msg_t* msg);

    /**
     * @brief 配置一个硬件过滤器
     * @param handle 驱动句柄 / Driver handle
     * @param filter_idx 要配置的硬件过滤器索引号 / Index of the hardware filter to configure
     * @param id 用于匹配的ID / ID to be matched
     * @param mask 用于匹配的掩码 (在掩码模式下) / Mask to be used for matching (in mask mode)
     * @return true 成功 / true on success
     */
    bool (*config_filter)(struct can_driver_s* handle, uint8_t filter_idx, uint32_t id, uint32_t mask);

    /**
     * @brief 使能或失能CAN相关的硬件中断
     * @param handle 驱动句柄 / Driver handle
     * @param enable true: 使能中断, false: 失能中断 / true: enable interrupts, false: disable interrupts
     */
    void (*set_interrupt_state)(struct can_driver_s* handle, bool enable);

    /**
     * @brief 获取当前的硬件错误状态
     * @param handle 驱动句柄 / Driver handle
     * @param status 指向can_status_t变量的指针，用于存储获取到的状态 / Pointer to a can_status_t variable to store the retrieved status
     */
    void (*get_error_state)(struct can_driver_s* handle, can_status_t* status);

} can_hal_interface_t;
