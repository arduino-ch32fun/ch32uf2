#include "common.h"

#if CH32UF2_USB_HS_HSI_CALIBRATION

#include "ch32fun.h"
#include "usb_hsi_calibration.h"

#if defined(CH32X315)

    // X315 calibrates HSI in hardware from USB SOF timing.
    void ch32uf2_usb_hsi_begin(void) {
        USBHSI->HSI_CAL_CR |= USBHSI_CAL_RST;
        USBHSI->HSI_CAL_CR &= ~USBHSI_CAL_RST;
        USBHSI->HSI_CAL_CR |= USBHSI_CAL_EN | USBHSI_SOF_FREE;
    }

    void ch32uf2_usb_hsi_bulk_reset(void) {}

    void ch32uf2_usb_hsi_bus_reset(void) {
        USBHSI->HSI_CAL_CR &= ~USBHSI_SFT_RST;
    }

    bool ch32uf2_usb_hsi_hold_bulk_out(void) { return false; }

    void ch32uf2_usb_hsi_service(void) {}

#else

    enum {
        HSI_TRIM_SHIFT = 3,
        HSI_TRIM_MAX = 31,
        HSI_TICKS_PER_FRAME = FUNCONF_SYSTEM_CORE_CLOCK / 1000,
        HSI_TICKS_PER_MICROFRAME = HSI_TICKS_PER_FRAME / 8,
        HSI_CALIBRATION_MICROFRAMES = 8192,
        HSI_CALIBRATION_TICKS = HSI_TICKS_PER_MICROFRAME * HSI_CALIBRATION_MICROFRAMES,
        USBHS_MICROFRAME_MASK = 0x3fff,

        #ifdef CH32V30x
            HSI_TRIM_STEP_TICKS = HSI_CALIBRATION_TICKS / 400,
        #else
            // H417: 50 kHz at 25 MHz. V4x7: 40 kHz at 20 MHz.
            HSI_TRIM_STEP_TICKS = HSI_CALIBRATION_TICKS / 500,
        #endif

        HSI_TARGET_ERROR_TICKS = HSI_CALIBRATION_TICKS / 2000,

    };

    static const int8_t trim_offsets[] = { 0, -1, 1, -2, 2 };

    static struct {
        uint32_t deadline;
        uint32_t first_tick;
        uint32_t last_tick;
        uint32_t last_poll_tick;
        uint32_t tried;
        uint32_t best_error;
        uint16_t last_microframe;
        uint16_t last_observed_microframe;
        uint16_t samples;
        uint8_t factory_trim;
        uint8_t trim;
        uint8_t best_trim;
        uint8_t next_offset;
        int center;
        bool detached;
        bool verifying;
        bool restore_factory;
        volatile bool active;
        bool bulk_out_pending;
        bool retry_on_reset;
        bool retried_high_speed;
    } calibration;

    static void change_trim(unsigned trim, uint32_t now);

    static void finish_calibration(void) {

        // A link established while trying another trim may have fallen back
        // to full speed. Negotiate once more with the measured trim selected.
        if ( ch32uf2_usb_hsi_high_speed() ) {
            calibration.retried_high_speed = false;
        } else if ( !calibration.retried_high_speed && calibration.best_error != UINT32_MAX ) {

            calibration.retried_high_speed = true;
            calibration.verifying = true;

            const uint32_t now = funSysTick32();

            change_trim(calibration.trim, now);

            // Give the host time to discard the previous full-speed connection.
            calibration.deadline = now + 1000U * HSI_TICKS_PER_FRAME;

            return;

        }

        calibration.active = false;
        calibration.retry_on_reset = calibration.best_error == UINT32_MAX && !calibration.bulk_out_pending;

        if ( calibration.bulk_out_pending ) {

            ch32uf2_usb_hsi_ack_bulk_out();

        }

    }

    static void change_trim(unsigned trim, uint32_t now) {

        // Keep the PHY disconnected while changing the oscillator feeding its PLL.
        ch32uf2_usb_hsi_detach();

        RCC->CTLR = (RCC->CTLR & ~RCC_HSITRIM) | (trim << HSI_TRIM_SHIFT);

        calibration.trim = trim;
        calibration.tried |= 1UL << trim;
        calibration.detached = true;
        calibration.deadline = now + 250U * HSI_TICKS_PER_FRAME;

    }

    static void choose_trim(uint32_t now, bool measured) {

        int32_t error = 0;

        if ( measured ) {

            int32_t microframes = calibration.samples - 1;
            error = (int32_t)(calibration.last_tick - calibration.first_tick) - microframes * HSI_TICKS_PER_MICROFRAME;
            error = (int64_t)error * HSI_CALIBRATION_MICROFRAMES / microframes;

        }

        uint32_t magnitude = error < 0 ? -error : error;

        if ( calibration.verifying ) {

            // Host reset/re-enumeration can outlast the verification window.
            // Without a new measurement, retain the best measured trim.
            if ( calibration.trim != calibration.factory_trim && measured && magnitude > calibration.best_error + HSI_TARGET_ERROR_TICKS ) {

                calibration.restore_factory = true;

                change_trim(calibration.factory_trim, now);

                return;

            }

            finish_calibration();

            return;

        }

        if ( measured ) {

            if ( magnitude < calibration.best_error ) {

                if ( calibration.best_error == UINT32_MAX ) {

                    // Use the nominal trim step to center the search. Measure all
                    // candidate settings since adjacent steps can vary by chip.
                    int correction = (magnitude + HSI_TRIM_STEP_TICKS / 2) / HSI_TRIM_STEP_TICKS;
                    int center = calibration.trim + (error < 0 ? correction : -correction);

                    calibration.center = center < 0 ? 0 : center > HSI_TRIM_MAX ? HSI_TRIM_MAX : center;
                    calibration.next_offset = 0;

                }

                calibration.best_error = magnitude;
                calibration.best_trim = calibration.trim;

            }

            if ( magnitude <= HSI_TARGET_ERROR_TICKS ) {

                finish_calibration();

                return;

            }

        }

        while ( calibration.next_offset < sizeof(trim_offsets) ) {

            int trim = calibration.center + trim_offsets[calibration.next_offset++];

            if ( trim >= 0 && trim <= HSI_TRIM_MAX && !(calibration.tried & (1UL << trim)) ) {

                change_trim(trim, now);

                return;

            }

        }

        if ( calibration.trim != calibration.best_trim ) {

            calibration.restore_factory = calibration.best_error == UINT32_MAX;
            calibration.verifying = !calibration.restore_factory;

            change_trim(calibration.best_trim, now);

            return;

        }

        finish_calibration();

    }

    static void service_calibration(void) {

        const uint32_t now = funSysTick32();
        const uint32_t poll_gap = now - calibration.last_poll_tick;
        calibration.last_poll_tick = now;

        if ( calibration.detached ) {

            if ( (int32_t)(now - calibration.deadline) >= 0 ) {

                calibration.detached = false;
                calibration.samples = 0;
                calibration.deadline = now + 4000U * HSI_TICKS_PER_FRAME;

                ch32uf2_usb_hsi_attach();

                if ( calibration.restore_factory ) {

                    finish_calibration();

                }

            }

            return;

        }

        uint16_t frame = ch32uf2_usb_hsi_frame();
        uint16_t microframe = ((frame & 0x7ff) << 3) | (frame >> 13);

        if ( frame != UINT16_MAX && microframe != calibration.last_observed_microframe ) {

            calibration.last_observed_microframe = microframe;

            // An interrupt can delay observation of a frame boundary. Keep
            // those samples out of the oscillator frequency measurement.
            if ( poll_gap > HSI_TICKS_PER_MICROFRAME ) {

                if ( (int32_t)(now - calibration.deadline) >= 0 ) {
                    choose_trim(now, false);
                }

                return;

            }

            uint16_t delta = (microframe - calibration.last_microframe) & USBHS_MICROFRAME_MASK;
            uint32_t elapsed = now - calibration.last_tick;
            uint32_t expected = delta * HSI_TICKS_PER_MICROFRAME;

            const uint32_t observation_slack = 2U * HSI_TICKS_PER_MICROFRAME;

            if ( !calibration.samples || delta > 16 || elapsed + observation_slack < expected || elapsed > expected + observation_slack ) {

                calibration.first_tick = now;
                calibration.samples = 1;

            } else {

                calibration.samples += delta;

            }

            calibration.last_microframe = microframe;
            calibration.last_tick = now;

            if ( calibration.samples > HSI_CALIBRATION_MICROFRAMES ) {

                choose_trim(now, true);

                return;

            }

        }

        if ( (int32_t)(now - calibration.deadline) >= 0 ) {

            choose_trim(now, false);

        }

    }

    void ch32uf2_usb_hsi_service(void) {

        if ( !calibration.active ) {
            return;
        }

        // USB bus reset and bulk OUT can update calibration state from the ISR.
        uint32_t status;

        __asm__ volatile ("csrrci %0, mstatus, 8" : "=r" (status) :: "memory");

        service_calibration();

        if ( status & 8U ) {
            __asm__ volatile ("csrsi mstatus, 8" ::: "memory");
        }

    }

    void ch32uf2_usb_hsi_begin(void) {

        // A later bus reset can restart measurement after booting without a host.
        calibration = (typeof(calibration)){0};
        calibration.factory_trim = (RCC->CTLR & RCC_HSITRIM) >> HSI_TRIM_SHIFT;
        calibration.trim = calibration.factory_trim;
        calibration.best_trim = calibration.factory_trim;
        calibration.center = calibration.factory_trim;
        calibration.tried = 1UL << calibration.factory_trim;
        calibration.best_error = UINT32_MAX;
        calibration.deadline = funSysTick32() + 4000U * HSI_TICKS_PER_FRAME;
        calibration.active = true;

    }

    void ch32uf2_usb_hsi_bus_reset(void) {

        if ( calibration.retry_on_reset ) {
            ch32uf2_usb_hsi_begin();
        } else {

            calibration.samples = 0;

            // A later host reset can fall back to full speed after calibration
            // finished. Let negotiation settle, then check the link at the
            // selected trim. A full-speed-only host gets only one reconnect.
            if ( !calibration.active && !calibration.retried_high_speed && calibration.best_error != UINT32_MAX ) {

                calibration.active = true;
                calibration.verifying = true;
                calibration.deadline = funSysTick32() + 250U * HSI_TICKS_PER_FRAME;

            }

        }

    }

    void ch32uf2_usb_hsi_bulk_reset(void) {

        calibration.bulk_out_pending = false;

    }

    bool ch32uf2_usb_hsi_hold_bulk_out(void) {

        calibration.retry_on_reset = false;
        calibration.bulk_out_pending = calibration.active;

        return calibration.active;

    }

#endif

#endif
