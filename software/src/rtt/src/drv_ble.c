#include "drv_ble.h"

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
#include "bf0_hal.h"
#ifdef BSP_BLE_SIBLES
#include "bf0_sibles_internal.h"
#include "bf0_ble_gap.h"
#endif
#endif

static rt_bool_t ble_initialized = RT_FALSE;

rt_err_t drv_ble_init(void)
{
    if (ble_initialized)
    {
        return RT_EOK;
    }

#if !defined(BSP_USING_PC_SIMULATOR) && !defined(SOC_SIMULATOR) && !defined(_WIN32)
#ifdef BSP_BLE_SIBLES
    sifli_ble_enable();
#endif
#endif

    ble_initialized = RT_TRUE;
    return RT_EOK;
}

rt_bool_t drv_ble_is_ready(void)
{
    if (!ble_initialized)
    {
        drv_ble_init();
    }
    return ble_initialized;
}

