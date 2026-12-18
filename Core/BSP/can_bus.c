#include "can_bus.h"
#include "board.h"
#include "can.h"
#include "config.h"

#define CAN_RX_QUEUE_SIZE       32U
#define CAN_RX_QUEUE_MASK       (CAN_RX_QUEUE_SIZE - 1U)
#define CAN_BUS_IT_MASK         (CAN_IT_RX_FIFO0_MSG_PENDING | \
                                 CAN_IT_RX_FIFO0_OVERRUN | \
                                 CAN_IT_ERROR | \
                                 CAN_IT_BUSOFF)
#define CAN_TX_EMPTY_MASK       (CAN_TSR_TME0 | CAN_TSR_TME1 | CAN_TSR_TME2)

typedef enum
{
    REC_IDLE = 0,
    REC_WAIT,
    REC_ENTER,
    REC_FLUSH,
    REC_EXIT,
    REC_SYNC,
    REC_FAILED
} RecoveryState;

static CanFrame rx_queue[CAN_RX_QUEUE_SIZE];
static volatile uint8_t rx_head;
static volatile uint8_t rx_tail;

static RecoveryState rec_state = REC_IDLE;
static uint32_t rec_wait_ms;
static uint32_t rec_attempt_ms;
static uint8_t rec_attempts;

static uint32_t lock(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void unlock(uint32_t primask)
{
    __set_PRIMASK(primask);
}

static bool configure_filter(uint32_t bank, uint16_t id)
{
    CAN_FilterTypeDef filter = {0};

    filter.FilterBank = bank;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh = (uint16_t)(id << 5);
    filter.FilterMaskIdHigh = 0xFFE0U;
    filter.FilterIdLow = 0x0000U;
    filter.FilterMaskIdLow = 0x0006U;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;

    return HAL_CAN_ConfigFilter(&hcan, &filter) == HAL_OK;
}

bool can_bus_init(uint8_t node_id)
{
    rec_state = REC_IDLE;
    rec_attempts = 0U;
    rx_head = 0U;
    rx_tail = 0U;
    can_bus_clear_error();

    if (!configure_filter(0U, (uint16_t)(0x100U + node_id)))
    {
        return false;
    }
    if (!configure_filter(1U, 0x080U))
    {
        return false;
    }
    if (HAL_CAN_Start(&hcan) != HAL_OK)
    {
        return false;
    }
    if (HAL_CAN_ActivateNotification(&hcan, CAN_BUS_IT_MASK) != HAL_OK)
    {
        return false;
    }
    return true;
}

bool can_bus_rx_push(const CanFrame *frame)
{
    uint32_t primask = lock();
    uint8_t next = (uint8_t)((rx_head + 1U) & CAN_RX_QUEUE_MASK);

    if (next == rx_tail)
    {
        unlock(primask);
        return false;
    }

    rx_queue[rx_head] = *frame;
    rx_head = next;
    unlock(primask);
    return true;
}

bool can_bus_read(CanFrame *frame)
{
    uint32_t primask = lock();

    if (rx_head == rx_tail)
    {
        unlock(primask);
        return false;
    }

    *frame = rx_queue[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1U) & CAN_RX_QUEUE_MASK);
    unlock(primask);
    return true;
}

void can_bus_flush(void)
{
    uint32_t primask = lock();

    rx_head = 0U;
    rx_tail = 0U;
    unlock(primask);
}

CanBusRxResult can_bus_hw_receive(CanFrame *frame)
{
    CAN_RxHeaderTypeDef header;
    uint8_t data[8];

    if (HAL_CAN_GetRxMessage(&hcan, CAN_RX_FIFO0, &header, data) != HAL_OK)
    {
        return CAN_BUS_RX_ERROR;
    }
    if (header.IDE != CAN_ID_STD || header.RTR != CAN_RTR_DATA || header.DLC != 8U)
    {
        return CAN_BUS_RX_INVALID;
    }

    frame->id = (uint16_t)header.StdId;
    for (uint8_t i = 0U; i < 8U; ++i)
    {
        frame->data[i] = data[i];
    }
    frame->rx_ms = HAL_GetTick();
    return CAN_BUS_RX_OK;
}

bool can_bus_send(const CanFrame *frame)
{
    CAN_TxHeaderTypeDef header;
    uint32_t mailbox;

    if (frame == 0 || !can_bus_is_normal())
    {
        return false;
    }
    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) == 0U)
    {
        return false;
    }

    header.StdId = frame->id;
    header.ExtId = 0U;
    header.IDE = CAN_ID_STD;
    header.RTR = CAN_RTR_DATA;
    header.DLC = 8U;
    header.TransmitGlobalTime = DISABLE;

    return HAL_CAN_AddTxMessage(&hcan, &header, frame->data, &mailbox) == HAL_OK;
}

uint32_t can_bus_error_code(void)
{
    return HAL_CAN_GetError(&hcan);
}

void can_bus_clear_error(void)
{
    hcan.ErrorCode = HAL_CAN_ERROR_NONE;
}

bool can_bus_is_bus_off(void)
{
    return (CAN1->ESR & CAN_ESR_BOFF) != 0U;
}

bool can_bus_is_recovering(void)
{
    return (rec_state == REC_WAIT) ||
           (rec_state == REC_ENTER) ||
           (rec_state == REC_FLUSH) ||
           (rec_state == REC_EXIT) ||
           (rec_state == REC_SYNC);
}

bool can_bus_recovery_failed(void)
{
    return rec_state == REC_FAILED;
}

bool can_bus_is_normal(void)
{
    if (rec_state != REC_IDLE)
    {
        return false;
    }
    if ((CAN1->MSR & CAN_MSR_INAK) != 0U)
    {
        return false;
    }
    if ((CAN1->ESR & CAN_ESR_BOFF) != 0U)
    {
        return false;
    }
    return true;
}

static void recovery_stop_irqs(void)
{
    CAN1->IER = 0U;
    NVIC_DisableIRQ(USB_LP_CAN1_RX0_IRQn);
    NVIC_DisableIRQ(CAN1_SCE_IRQn);
    NVIC_ClearPendingIRQ(USB_LP_CAN1_RX0_IRQn);
    NVIC_ClearPendingIRQ(CAN1_SCE_IRQn);
}

static void recovery_start_irqs(void)
{
    NVIC_ClearPendingIRQ(USB_LP_CAN1_RX0_IRQn);
    NVIC_ClearPendingIRQ(CAN1_SCE_IRQn);
    CAN1->IER = CAN_BUS_IT_MASK;
    NVIC_EnableIRQ(USB_LP_CAN1_RX0_IRQn);
    NVIC_EnableIRQ(CAN1_SCE_IRQn);
}

static void recovery_abort_tx(void)
{
    uint32_t tsr = CAN1->TSR;
    uint32_t abort_mask = 0U;

    if ((tsr & CAN_TSR_TME0) == 0U)
    {
        abort_mask |= CAN_TSR_ABRQ0;
    }
    if ((tsr & CAN_TSR_TME1) == 0U)
    {
        abort_mask |= CAN_TSR_ABRQ1;
    }
    if ((tsr & CAN_TSR_TME2) == 0U)
    {
        abort_mask |= CAN_TSR_ABRQ2;
    }
    if (abort_mask != 0U)
    {
        CAN1->TSR |= abort_mask;
    }
}

static void recovery_clear_hw(void)
{
    uint32_t i;

    for (i = 0U; i < 4U; ++i)
    {
        if ((CAN1->RF0R & CAN_RF0R_FMP0) == 0U)
        {
            break;
        }
        CAN1->RF0R = CAN_RF0R_RFOM0;
    }
    CAN1->RF0R = CAN_RF0R_FOVR0;
    CAN1->TSR = CAN_TSR_RQCP0 | CAN_TSR_RQCP1 | CAN_TSR_RQCP2;
    __HAL_CAN_CLEAR_FLAG(&hcan, CAN_FLAG_ERRI);
}

static void recovery_attempt_failed(uint32_t now)
{
    can_bus_flush();

    if (rec_attempts >= CAN_RECOVERY_ATTEMPTS)
    {
        CAN1->IER = 0U;
        rec_state = REC_FAILED;
        return;
    }

    rec_wait_ms = now;
    rec_state = REC_WAIT;
}

void can_bus_recover(uint32_t now)
{
    if (rec_state == REC_FAILED)
    {
        return;
    }

    if (rec_state == REC_IDLE)
    {
        if (!can_bus_is_bus_off())
        {
            return;
        }

        board_fault(BOARD_EVT_BUS_OFF);
        can_bus_flush();
        recovery_stop_irqs();
        rec_attempts = 0U;
        rec_wait_ms = now;
        rec_state = REC_WAIT;
        return;
    }

    if (rec_state == REC_WAIT)
    {
        if ((uint32_t)(now - rec_wait_ms) < CAN_RECOVERY_WAIT_MS)
        {
            return;
        }
        if (rec_attempts >= CAN_RECOVERY_ATTEMPTS)
        {
            rec_state = REC_FAILED;
            return;
        }

        rec_attempts++;
        rec_attempt_ms = now;
        CAN1->MCR |= CAN_MCR_INRQ;
        rec_state = REC_ENTER;
        return;
    }

    if ((uint32_t)(now - rec_attempt_ms) >= CAN_RECOVERY_TIMEOUT_MS)
    {
        recovery_attempt_failed(now);
        return;
    }

    if (rec_state == REC_ENTER)
    {
        if ((CAN1->MSR & CAN_MSR_INAK) != 0U)
        {
            recovery_abort_tx();
            rec_state = REC_FLUSH;
        }
        return;
    }

    if (rec_state == REC_FLUSH)
    {
        if ((CAN1->TSR & CAN_TX_EMPTY_MASK) == CAN_TX_EMPTY_MASK)
        {
            recovery_clear_hw();
            CAN1->MCR &= ~CAN_MCR_INRQ;
            rec_state = REC_EXIT;
        }
        return;
    }

    if (rec_state == REC_EXIT)
    {
        if ((CAN1->MSR & CAN_MSR_INAK) == 0U)
        {
            rec_state = REC_SYNC;
        }
        return;
    }

    if (rec_state == REC_SYNC)
    {
        if ((CAN1->MSR & CAN_MSR_INAK) == 0U && (CAN1->ESR & CAN_ESR_BOFF) == 0U)
        {
            can_bus_clear_error();
            rec_attempts = 0U;
            rec_state = REC_IDLE;
            recovery_start_irqs();
        }
    }
}
