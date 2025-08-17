/**
 * @file stm32f4_can_hal.c
 * @author Philo9100
 * @date 2025-07-21
 * @brief CAN驱动程序的硬件抽象层(HAL)针对STM32F4系列的具体实现
 *
 * @copyright Copyright (c) 2025
 *
 * 本文件是驱动架构的“适配器”或“翻译官”。
 * 它将 can_hal_if.h 中定义的标准、抽象的硬件操作，
 * 翻译成针对STM32F4系列CAN外设的具体ST HAL库函数调用。
 * This file acts as the "adapter" or "translator" for the driver architecture.
 * It translates the standard, abstract hardware operations defined in can_hal_if.h
 * into specific ST HAL library function calls for the STM32F4 series CAN peripheral.
 */

#include "can_core.h"
#include "main.h" // 包含由CubeMX生成的硬件句柄定义，如 hcan1

/*===========================================================================*/
/* 外部变量声明                               */
/* External Variable Declarations                */
/*===========================================================================*/

// 假设驱动实例和硬件句柄在main.c中定义，这里使用extern来引用它们。
// 这是连接HAL层和Core层的关键。在多实例场景下，需要更复杂的句柄管理机制。
// Assuming driver instances and hardware handles are defined in main.c,
// use extern to reference them here. This is key to connecting the HAL and Core layers.
// A more complex handle management mechanism is needed for multi-instance scenarios.
extern can_driver_s g_can1_driver;
extern CAN_HandleTypeDef hcan1;


/*===========================================================================*/
/* 静态HAL接口函数实现                          */
/* Static HAL Interface Function Implementations */
/*===========================================================================*/

static bool stm32f4_init(struct can_driver_s* handle) {
    // CubeMX已经完成了大部分初始化工作。
    // 此函数可以留空，或用于执行一些CubeMX未覆盖的特定初始化。
    // CubeMX has already performed most of the initialization.
    // This function can be left empty or used for specific initializations not covered by CubeMX.
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    return (hcan != NULL);
}

static void stm32f4_deinit(struct can_driver_s* handle) {
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    HAL_CAN_DeInit(hcan);
}

static bool stm32f4_start(struct can_driver_s* handle) {
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    // 激活所有需要的CAN中断通知
    // Activate all necessary CAN interrupt notifications.
    if (HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING |
                                           CAN_IT_TX_MAILBOX_EMPTY |
                                           CAN_IT_ERROR_WARNING |
                                           CAN_IT_ERROR_PASSIVE |
                                           CAN_IT_BUS_OFF |
                                           CAN_IT_LAST_ERROR_CODE |
                                           CAN_IT_ERROR) != HAL_OK) {
        return false;
    }
    return HAL_CAN_Start(hcan) == HAL_OK;
}

static void stm32f4_stop(struct can_driver_s* handle) {
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    HAL_CAN_Stop(hcan);
}

static uint8_t stm32f4_write_to_mailbox(struct can_driver_s* handle, const can_msg_t* msg) {
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    CAN_TxHeaderTypeDef tx_header;
    uint32_t tx_mailbox;

    // 检查是否有空闲的发送邮箱
    if (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0) {
        return 0; // 返回0表示失败
    }

    tx_header.DLC = msg->len;
    tx_header.RTR = CAN_RTR_DATA; // 我们只处理数据帧
    if (msg->is_extended) {
        tx_header.ExtId = msg->id;
        tx_header.IDE = CAN_ID_EXT;
    } else {
        tx_header.StdId = msg->id;
        tx_header.IDE = CAN_ID_STD;
    }

    // 调用ST HAL库函数发送消息
    if (HAL_CAN_AddTxMessage(hcan, &tx_header, (uint8_t*)msg->data, &tx_mailbox) == HAL_OK) {
        // HAL库返回的邮箱索引是0,1,2。我们的接口约定返回1,2,3。
        return (uint8_t)(tx_mailbox + 1);
    }

    return 0;
}

static bool stm32f4_config_filter(struct can_driver_s* handle, uint8_t filter_idx, uint32_t id, uint32_t mask) {
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    CAN_FilterTypeDef filter_config;

    filter_config.FilterBank = filter_idx;
    filter_config.FilterMode = CAN_FILTERMODE_IDMASK; // 使用掩码模式
    filter_config.FilterScale = CAN_FILTERSCALE_32BIT; // 使用32位尺度

    // 对于标准ID，ID和掩码需要左移5位，以对齐32位寄存器
    // For standard IDs, the ID and mask need to be shifted left by 5 bits to align with the 32-bit register.
    filter_config.FilterIdHigh = (uint16_t)((id << 5) & 0xFFFF);
    filter_config.FilterIdLow = 0x0000;
    filter_config.FilterMaskIdHigh = (uint16_t)((mask << 5) & 0xFFFF);
    filter_config.FilterMaskIdLow = 0x0000;

    filter_config.FilterFIFOAssignment = CAN_RX_FIFO0; // 将通过的消息放入FIFO0
    filter_config.FilterActivation = ENABLE;
    
    // SlaveStartFilterBank用于双CAN控制器时划分过滤器组，这里可以设为14
    // SlaveStartFilterBank is used to partition filter banks for dual CAN controllers, can be set to 14 here.
    filter_config.SlaveStartFilterBank = 14;

    return HAL_CAN_ConfigFilter(hcan, &filter_config) == HAL_OK;
}

static void stm32f4_set_interrupt_state(struct can_driver_s* handle, bool enable) {
    // 在start函数中通过ActivateNotification统一管理，此函数可以留空
    // Managed uniformly via ActivateNotification in the start function, this can be left empty.
    (void)handle;
    (void)enable;
}

static void stm32f4_get_error_state(struct can_driver_s* handle, can_status_t* status) {
    CAN_HandleTypeDef* hcan = (CAN_HandleTypeDef*)handle->config->low_level_handle;
    uint32_t error_code = HAL_CAN_GetError(hcan);

    if ((error_code & HAL_CAN_ERROR_BOF) != 0) {
        *status = CAN_STATUS_BUS_OFF;
    } else if ((error_code & HAL_CAN_ERROR_EPV) != 0) {
        *status = CAN_STATUS_ERROR_PASSIVE;
    } else {
        *status = CAN_STATUS_OK;
    }
}


/*===========================================================================*/
/* 全局HAL接口实例定义                          */
/* Global HAL Interface Instance Definition      */
/*===========================================================================*/

// 这是我们为STM32F4平台实现的硬件抽象层接口实例
// This is the hardware abstraction layer interface instance we implemented for the STM32F4 platform.
const can_hal_interface_t g_stm32f4_can_hal_if = {
    .init = stm32f4_init,
    .deinit = stm32f4_deinit,
    .start = stm32f4_start,
    .stop = stm32f4_stop,
    .write_to_mailbox = stm32f4_write_to_mailbox,
    .config_filter = stm32f4_config_filter,
    .set_interrupt_state = stm32f4_set_interrupt_state,
    .get_error_state = stm32f4_get_error_state,
};


/*===========================================================================*/
/* ST官方HAL库中断回调函数                      */
/* ST Official HAL Library Interrupt Callback Functions */
/*===========================================================================*/

/**
 * @brief FIFO 0 消息挂起回调函数
 * @note  这是真正的硬件中断触发点。当硬件接收到消息并放入FIFO0后，此函数被调用。
 * This is the actual hardware interrupt trigger point. This function is called
 * when the hardware receives a message and places it in FIFO0.
 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan) {
    CAN_RxHeaderTypeDef rx_header;
    can_msg_t received_msg;

    if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rx_header, received_msg.data) == HAL_OK) {
        // 将ST HAL库的头结构翻译成我们自己的标准消息结构
        received_msg.len = rx_header.DLC;
        if (rx_header.IDE == CAN_ID_EXT) {
            received_msg.is_extended = true;
            received_msg.id = rx_header.ExtId;
        } else {
            received_msg.is_extended = false;
            received_msg.id = rx_header.StdId;
        }

        // 根据硬件句柄，调用对应驱动实例的核心层ISR处理函数
        if (hcan->Instance == CAN1) {
            can_core_handle_rx_isr(&g_can1_driver, &received_msg);
        }
        // else if (hcan->Instance == CAN2) { ... } // for CAN2
    }
}

/**
 * @brief 发送邮箱0空闲回调
 */
void HAL_CAN_TxMailbox0CompleteCallback(CAN_HandleTypeDef *hcan) {
    if (hcan->Instance == CAN1) {
        can_core_handle_tx_complete_isr(&g_can1_driver, 0);
    }
}

/**
 * @brief 发送邮箱1空闲回调
 */
void HAL_CAN_TxMailbox1CompleteCallback(CAN_HandleTypeDef *hcan) {
    if (hcan->Instance == CAN1) {
        can_core_handle_tx_complete_isr(&g_can1_driver, 1);
    }
}

/**
 * @brief 发送邮箱2空闲回调
 */
void HAL_CAN_TxMailbox2CompleteCallback(CAN_HandleTypeDef *hcan) {
    if (hcan->Instance == CAN1) {
        can_core_handle_tx_complete_isr(&g_can1_driver, 2);
    }
}

/**
 * @brief 错误回调
 */
void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *hcan) {
    if (hcan->Instance == CAN1) {
        can_core_handle_error_isr(&g_can1_driver);
    }
}
