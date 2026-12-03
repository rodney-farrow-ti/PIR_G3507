/*
 * Copyright (c) 2023, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "ti_msp_dl_config.h"

/* PIR outputs are polled every 10 ms */
#define POLL_PERIOD_MS      (10)
#define POLL_DELAY_CYCLES   (CPUCLK_FREQ / 1000 * POLL_PERIOD_MS)

/* External LEDs stay ON this long after the last PIR threshold crossing */
#define MOTION_HOLD_MS      (60000)
#define MOTION_HOLD_TICKS   (MOTION_HOLD_MS / POLL_PERIOD_MS)

#define EXT_LEDS_PINS (GPIO_EXT_LEDS_LED_PA28_PIN | GPIO_EXT_LEDS_LED_PA31_PIN)
#define ALL_LED_PINS  (EXT_LEDS_PINS | GPIO_EXT_LEDS_BP_RED_PIN | \
                       GPIO_EXT_LEDS_BP_YELLOW_PIN)

/*
 * Debug aids, inspect/modify from the debugger:
 *   gLedsEnabled  - set false to keep every LED off (PIR is still sampled)
 *   gPollCount    - number of 10 ms polls since reset
 *   gHiCount      - polls where OUT_HI was high
 *   gLoCount      - polls where OUT_LO was high
 */
volatile bool gLedsEnabled = true;
volatile uint32_t gPollCount = 0;
volatile uint32_t gHiCount = 0;
volatile uint32_t gLoCount = 0;

int main(void)
{
    uint32_t holdTicks = 0;

    /* Power on GPIO, initialize pins as digital outputs */
    SYSCFG_DL_init();

    /* Onboard LaunchPad LEDs disabled for now: keep them OFF */
    DL_GPIO_clearPins(GPIO_LEDS_PORT, GPIO_LEDS_USER_LED_1_PIN |
                                          GPIO_LEDS_USER_LED_2_PIN |
                                          GPIO_LEDS_USER_LED_3_PIN |
                                          GPIO_LEDS_USER_TEST_PIN);

    while (1) {
        /*
         * BOOSTXL-TLV8544PIR window comparator outputs:
         *   OUT_HI (PB18, BP pin 25) high when PIR signal > 3/4 Vcc
         *   OUT_LO (PA18, BP pin 26) high when PIR signal < 1/4 Vcc
         */
        bool outHi = DL_GPIO_readPins(GPIO_PIR_OUT_HI_PORT,
                         GPIO_PIR_OUT_HI_PIN) != 0;
        bool outLo = DL_GPIO_readPins(GPIO_PIR_OUT_LO_PORT,
                         GPIO_PIR_OUT_LO_PIN) != 0;

        gPollCount++;
        if (outHi) {
            gHiCount++;
        }
        if (outLo) {
            gLoCount++;
        }

        /* BoosterPack red/yellow LEDs mirror the raw comparator outputs */
        if (outHi) {
            DL_GPIO_setPins(GPIO_EXT_LEDS_PORT, GPIO_EXT_LEDS_BP_RED_PIN);
        } else {
            DL_GPIO_clearPins(GPIO_EXT_LEDS_PORT, GPIO_EXT_LEDS_BP_RED_PIN);
        }
        if (outLo) {
            DL_GPIO_setPins(GPIO_EXT_LEDS_PORT, GPIO_EXT_LEDS_BP_YELLOW_PIN);
        } else {
            DL_GPIO_clearPins(GPIO_EXT_LEDS_PORT, GPIO_EXT_LEDS_BP_YELLOW_PIN);
        }

        /*
         * Either threshold crossing counts as motion. The hold time bridges
         * the gap between the high and low crossings so the LEDs don't
         * flicker, and turns them off once motion has stopped.
         */
        if (outHi || outLo) {
            holdTicks = MOTION_HOLD_TICKS;
        } else if (holdTicks > 0) {
            holdTicks--;
        }

        if (holdTicks > 0) {
            DL_GPIO_setPins(GPIO_EXT_LEDS_PORT, EXT_LEDS_PINS);
        } else {
            DL_GPIO_clearPins(GPIO_EXT_LEDS_PORT, EXT_LEDS_PINS);
        }

        if (!gLedsEnabled) {
            DL_GPIO_clearPins(GPIO_EXT_LEDS_PORT, ALL_LED_PINS);
        }

        delay_cycles(POLL_DELAY_CYCLES);
    }
}
