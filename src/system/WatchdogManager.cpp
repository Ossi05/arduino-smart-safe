#include "WatchdogManager.h"

volatile bool WatchdogManager::watchdogInterruptTriggered = false;

extern "C" void WDT_IRQHandler(void)
{
    if (NRF_WDT->EVENTS_TIMEOUT != 0)
    {
        NRF_WDT->EVENTS_TIMEOUT = 0;
        WatchdogManager::handleWatchdogInterrupt();
    }
}

void WatchdogManager::handleWatchdogInterrupt()
{
    watchdogInterruptTriggered = true;
    NRF_POWER->GPREGRET2 = EMERGENCY_FAULT_MARKER_VALUE;
}

WatchdogManager::WatchdogManager()
    : watchdogResetOccurred(false),
      emergencyMarkerDetected(false),
      resetReasonChecked(false)
{
}

void WatchdogManager::checkAndClearResetReason()
{
    if (resetReasonChecked)
    {
        return;
    }

    if ((NRF_POWER->RESETREAS & POWER_RESETREAS_DOG_Msk) != 0)
    {
        watchdogResetOccurred = true;
        NRF_POWER->RESETREAS = POWER_RESETREAS_DOG_Msk; // Write-1-to-clear
    }

    if ((NRF_POWER->GPREGRET2 & 0xFFUL) == EMERGENCY_FAULT_MARKER_VALUE)
    {
        emergencyMarkerDetected = true;
        watchdogInterruptTriggered = true;
        watchdogResetOccurred = true;
        NRF_POWER->GPREGRET2 = EMERGENCY_MARKER_CLEARED_VALUE;
    }

    resetReasonChecked = true;
}

void WatchdogManager::begin()
{
    if (!resetReasonChecked)
    {
        checkAndClearResetReason();
    }

    if ((NRF_WDT->RUNSTATUS & WDT_RUNSTATUS_RUNSTATUS_Msk) ==
        (WDT_RUNSTATUS_RUNSTATUS_Running << WDT_RUNSTATUS_RUNSTATUS_Pos))
    {
        return;
    }

    NRF_WDT->CONFIG = (WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos) |
                      (WDT_CONFIG_HALT_Pause << WDT_CONFIG_HALT_Pos);

    NRF_WDT->CRV = WATCHDOG_COUNTER_RELOAD_VALUE;
    NRF_WDT->RREN = WDT_RREN_RR0_Msk;

    // Enable the pre-reset timeout interrupt at highest priority (~61 us window)
    NRF_WDT->EVENTS_TIMEOUT = 0;
    NRF_WDT->INTENSET = WDT_INTENSET_TIMEOUT_Msk;
    NVIC_SetPriority(WDT_IRQn, 0);
    NVIC_ClearPendingIRQ(WDT_IRQn);
    NVIC_EnableIRQ(WDT_IRQn);

    NRF_WDT->TASKS_START = 1;
}

void WatchdogManager::resetWatchdog()
{
    NRF_WDT->RR[0] = WDT_RR_RR_Reload;
}

bool WatchdogManager::wasResetByWatchdog() const
{
    return watchdogResetOccurred;
}

bool WatchdogManager::wasWatchdogInterruptTriggered() const
{
    return emergencyMarkerDetected || watchdogInterruptTriggered;
}