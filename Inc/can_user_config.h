/**
 * @file can_user_config.h
 * @author Philo9100
 * @date 2025-07-21
 * @brief 驱动程序的用户配置层
 *
 * @copyright Copyright (c) 2025
 *
 * 在此文件中，用户可以根据具体的项目需求和资源限制，
 * 对驱动的关键参数进行配置。
 * In this file, the user can configure key parameters of the driver
 * according to specific project requirements and resource constraints.
 */

#pragma once

/*===========================================================================*/
/* 资源配置宏                                                                 */
/* Resource Configuration Macros                                             */
/*===========================================================================*/

/**
 * @brief 定义驱动支持的最大CAN外设实例数量
 * @note  例如，如果同时使用CAN1和CAN2，则设置为2。
 * Defines the maximum number of CAN peripheral instances supported by the driver.
 * e.g., set to 2 if using both CAN1 and CAN2.
 */
#define CAN_MAX_INSTANCES           2

/**
 * @brief 定义每个驱动实例的消息池大小 (用于零拷贝)
 * @note  这个值决定了可以同时存在（被应用层持有、在发送队列中、
 * 或正在被硬件发送）的消息对象的总数。
 * Defines the message pool size for each driver instance (for zero-copy).
 * This value determines the total number of message objects that can exist
 * simultaneously (held by the application, in the tx queue, or being sent by hardware).
 */
#define CAN_MSG_POOL_SIZE           32

/**
 * @brief 定义每个驱动实例的软件发送队列大小
 * @note  当硬件发送邮箱全满时，待发送的消息会进入此队列排队。
 * Defines the software transmit queue size for each driver instance.
 * When the hardware transmit mailboxes are full, messages to be sent
 * will be enqueued here.
 */
#define CAN_TX_QUEUE_SIZE           16

/**
 * @brief 定义每个驱动实例支持的最大订阅数量
 * @note  这个值决定了应用层可以为多少个不同的CAN ID注册回调函数。
 * Defines the maximum number of subscriptions supported by each driver instance.
 * This value determines how many different CAN IDs the application can
 * register callback functions for.
 */
#define CAN_MAX_SUBSCRIPTIONS       32


/*===========================================================================*/
/* 功能配置宏                               */
/* Feature Configuration Macros                  */
/*===========================================================================*/

/**
 * @brief 是否启用驱动核心的断言检查
 * @note  在开发和调试阶段建议开启(1)，可以帮助快速定位参数错误等问题。
 * 在发布最终产品时可以考虑关闭(0)以节省代码空间和执行时间。
 * Enables or disables assertion checks in the driver core.
 * Recommended to be enabled (1) during development and debugging to quickly
 * identify issues like parameter errors. Can be disabled (0) in the final
 * product release to save code space and execution time.
 */
#define CAN_CORE_ASSERT_ENABLED     1


/*===========================================================================*/
/* 调试宏定义                                                                 */
/* Debug Macro Definition                                                    */
/*===========================================================================*/

#if CAN_CORE_ASSERT_ENABLED
    /**
     * @brief 断言宏
     * @note  用户可以根据自己的项目需求，将此宏重定向到自己的断言处理函数。
     * 默认实现为无限循环，以便在调试器中定位问题。
     * Assertion macro.
     * The user can redirect this macro to their own assertion handling function
     * based on project needs. The default implementation is an infinite loop
     * to facilitate problem location in the debugger.
     */
    #define CAN_ASSERT(expr)    if(!(expr)) { while(1); }
#else
    // 如果禁用了断言，则将宏定义为空，编译器会将其优化掉
    // If assertions are disabled, define the macro as empty,
    // and the compiler will optimize it out.
    #define CAN_ASSERT(expr)    ((void)0)
#endif

