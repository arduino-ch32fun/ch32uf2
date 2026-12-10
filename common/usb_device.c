#include "common.h"

#if CH32UF2_SHARED_USB

#include "board_api.h"
#include "usb_device.h"
#include "usb_strings.h"
#include "usb_protocol.h"
#include "uf2.h"
#include <string.h>

#define CH32UF2_MSC_CBW_SIGNATURE 0x43425355UL
#define CH32UF2_MSC_CSW_SIGNATURE 0x53425355UL

typedef struct __attribute__((packed)) {
    uint32_t signature;
    uint32_t tag;
    uint32_t bytes;
    uint8_t flags;
    uint8_t lun;
    uint8_t length;
    uint8_t command[16];
} CBW;

typedef struct __attribute__((packed)) {
    uint32_t signature;
    uint32_t tag;
    uint32_t residue;
    uint8_t status;
} CSW;

enum {
    BOT_COMMAND,
    BOT_READ,
    BOT_WRITE,
    BOT_RESPONSE,
    BOT_STATUS,
    BOT_RESET
};

static uint8_t ep0[CH32UF2_EP0_SIZE] __attribute__((aligned(4)));
static uint8_t sector[512] __attribute__((aligned(4)));
static CBW cbw;
static CSW csw __attribute__((aligned(4)));
static WriteState writes;
static const uint8_t* control_data;
static uint16_t control_left;
static uint16_t control_requested;
static uint8_t pending_address;
static uint8_t configuration;
static uint8_t bot_state;
static uint16_t packet_offset;
static uint32_t lba;
static uint16_t sectors_left;

static const uint8_t device_descriptor[] = {
    18, USB_DESCRIPTOR_DEVICE, 0x00, 0x02, 0, 0, 0, CH32UF2_EP0_SIZE,
    CH32UF2_USB_VID & 0xff, CH32UF2_USB_VID >> 8, CH32UF2_USB_PID & 0xff, CH32UF2_USB_PID >> 8, 0x01, 0x01, 1, 2, 0, 1
};

#define CH32UF2_FULL_SPEED_CONFIGURATION(descriptor_type) \
    9, descriptor_type, 32, 0, 1, 1, 0, 0x80, 50, \
    9, USB_DESCRIPTOR_INTERFACE, 0, 0, 2, 8, 6, 0x50, 0, \
    7, USB_DESCRIPTOR_ENDPOINT, 0x01, 2, 64, 0, 0, \
    7, USB_DESCRIPTOR_ENDPOINT, 0x82, 2, 64, 0, 0

static const uint8_t configuration_fs[] = {CH32UF2_FULL_SPEED_CONFIGURATION(USB_DESCRIPTOR_CONFIGURATION)};
static const uint8_t configuration_other_speed[] = {CH32UF2_FULL_SPEED_CONFIGURATION(USB_DESCRIPTOR_OTHER_SPEED)};

#undef CH32UF2_FULL_SPEED_CONFIGURATION

#define CH32UF2_HIGH_SPEED_CONFIGURATION(descriptor_type) \
    9, descriptor_type, 32, 0, 1, 1, 0, 0x80, 50, \
    9, USB_DESCRIPTOR_INTERFACE, 0, 0, 2, 8, 6, 0x50, 0, \
    7, USB_DESCRIPTOR_ENDPOINT, 0x01, 2, 0x00, 0x02, 0, \
    7, USB_DESCRIPTOR_ENDPOINT, 0x82, 2, 0x00, 0x02, 0

static const uint8_t configuration_hs[] = {CH32UF2_HIGH_SPEED_CONFIGURATION(USB_DESCRIPTOR_CONFIGURATION)};
static const uint8_t configuration_other_speed_hs[] = {CH32UF2_HIGH_SPEED_CONFIGURATION(USB_DESCRIPTOR_OTHER_SPEED)};

#undef CH32UF2_HIGH_SPEED_CONFIGURATION

static const uint8_t qualifier[] = {10, USB_DESCRIPTOR_DEVICE_QUALIFIER, 0, 2, 0, 0, 0, 64, 1, 0};

static bool high_speed(void) {

    #if CH32UF2_USB_HS && defined(CH32UF2_USB_HSD_REGISTERS)
        return ch32uf2_usb_hw_high_speed();
    #else
        return CH32UF2_USB_HS;
    #endif

}

static void put_be32(uint8_t* destination, uint32_t value) {

    destination[0] = value >> 24;
    destination[1] = value >> 16;
    destination[2] = value >> 8;
    destination[3] = value;

}

static void control_send(void) {

    uint16_t length = control_left > CH32UF2_EP0_SIZE ? CH32UF2_EP0_SIZE : control_left;

    if ( length ) {

        if ( control_data != ep0 ) {
            memcpy(ep0, control_data, length);
        }

        control_data += length;
        control_left -= length;

    }

    ch32uf2_usb_hw_ep0_in(ep0, length);

}

static void control_status(void) {

    control_left = 0;

    ch32uf2_usb_hw_ep0_in(ep0, 0);

}

static void receive_command(void) {

    bot_state = BOT_COMMAND;

    ch32uf2_usb_hw_bulk_out(sector, sizeof(cbw));

}

static void send_status(void) {

    bot_state = BOT_STATUS;

    ch32uf2_usb_hw_bulk_in(&csw, sizeof(csw));

}

static void fail_command(uint8_t status) {

    csw.status = status;

    send_status();

}

static void send_next_read_packet(void) {

    const uint16_t left = 512 - packet_offset;
    const uint16_t packet_size = high_speed() ? 512 : 64;
    const uint16_t length = left > packet_size ? packet_size : left;

    ch32uf2_usb_hw_bulk_in(sector + packet_offset, length);

    packet_offset += length;

}

static void receive_next_write_packet(void) {

    const uint16_t left = 512 - packet_offset;
    const uint16_t packet_size = high_speed() ? 512 : 64;
    const uint16_t length = left > packet_size ? packet_size : left;

    ch32uf2_usb_hw_bulk_out(sector + packet_offset, length);

}

static void send_response(uint16_t length) {

    if ( length > cbw.bytes ) {

        length = cbw.bytes;
        csw.status = BOT_STATUS_PHASE_ERROR;

    }

    csw.residue -= length;
    bot_state = BOT_RESPONSE;

    ch32uf2_usb_hw_bulk_in(sector, length);

}

static void scsi_command(void) {

    const uint8_t* command = cbw.command;
    csw.signature = CH32UF2_MSC_CSW_SIGNATURE;
    csw.tag = cbw.tag;
    csw.residue = cbw.bytes;
    csw.status = BOT_STATUS_PASSED;

    memset(sector, 0, 36);

    switch ( command[0] ) {

        case SCSI_READ_10:
        case SCSI_WRITE_10:

            lba = ((uint32_t)command[2] << 24) | ((uint32_t)command[3] << 16) | ((uint32_t)command[4] << 8) | command[5];
            sectors_left = ((uint16_t)command[7] << 8) | command[8];

            if ( cbw.bytes != (uint32_t)sectors_left * 512 || (command[0] == SCSI_READ_10) != !!(cbw.flags & BOT_DIRECTION_IN) || lba >= CH32UF2_NUM_BLOCKS || sectors_left > CH32UF2_NUM_BLOCKS - lba ) {

                fail_command(BOT_STATUS_PHASE_ERROR);

                return;

            }

            if ( !sectors_left ) {

                send_status();

                return;

            }

            packet_offset = 0;

            if ( command[0] == SCSI_READ_10 ) {

                bot_state = BOT_READ;

                uf2_read_block(lba, sector);

                send_next_read_packet();

            } else {

                bot_state = BOT_WRITE;

                receive_next_write_packet();

            }

            return;

        case SCSI_INQUIRY:

            sector[1] = 0x80;
            sector[2] = 2;
            sector[3] = 2;
            sector[4] = 31;

            memcpy(sector + 8, "CH32    UF2 Bootloader  1.0 ", 28);

            send_response(command[4] < 36 ? command[4] : 36);

            return;

        case SCSI_REQUEST_SENSE:

            sector[0] = 0x70;
            sector[7] = 10;

            send_response(command[4] < 18 ? command[4] : 18);

            return;

        case SCSI_MODE_SENSE_6:

            sector[0] = 3;

            send_response(command[4] < 4 ? command[4] : 4);

            return;

        case SCSI_READ_CAPACITY_10:

            put_be32(sector, CH32UF2_NUM_BLOCKS - 1);
            put_be32(sector + 4, 512);

            send_response(8);

            return;

        case SCSI_READ_FORMAT_CAPACITIES:

            sector[3] = 8;

            put_be32(sector + 4, CH32UF2_NUM_BLOCKS);

            sector[8] = 2;
            sector[10] = 2;

            send_response(12);

            return;

        case SCSI_TEST_UNIT_READY:
        case SCSI_START_STOP_UNIT:
        case SCSI_PREVENT_ALLOW_MEDIUM_REMOVAL:
        case SCSI_SYNCHRONIZE_CACHE_10:

            send_status();

            return;

        default:

            fail_command(BOT_STATUS_FAILED);

            return;

    }

}

void ch32uf2_usb_bus_reset(void) {

    pending_address = 0;
    configuration = 0;
    control_left = 0;

    ch32uf2_usb_hw_set_address(0);

    ch32uf2_usb_hw_bulk_reset();

    receive_command();

    ch32uf2_usb_hw_ep0_out();

}

void ch32uf2_usb_setup_received(const CH32UF2Setup* setup) {

    control_data = 0;
    control_left = 0;
    control_requested = setup->length;

    if ( setup->type == USB_REQUEST_IN_DEVICE && setup->request == USB_REQUEST_GET_DESCRIPTOR ) {

        switch ( setup->value >> 8 ) {

            case USB_DESCRIPTOR_DEVICE:

                control_data = device_descriptor;
                control_left = sizeof(device_descriptor);

                break;

            case USB_DESCRIPTOR_CONFIGURATION:

                control_data = high_speed() ? configuration_hs : configuration_fs;
                control_left = sizeof(configuration_fs);

                break;

            case USB_DESCRIPTOR_STRING:

                control_data = ch32uf2_usb_string(setup->value & 0xff);

                if ( control_data ) {

                    control_left = control_data[0];

                }

                break;

            case USB_DESCRIPTOR_DEVICE_QUALIFIER:

                if ( CH32UF2_USB_HS ) {

                    control_data = qualifier;
                    control_left = sizeof(qualifier);

                }

                break;

            case USB_DESCRIPTOR_OTHER_SPEED:

                if ( CH32UF2_USB_HS ) {

                    control_data = high_speed() ? configuration_other_speed : configuration_other_speed_hs;
                    control_left = sizeof(configuration_other_speed);

                }

                break;
        }

    } else if ( setup->type == USB_REQUEST_OUT_DEVICE && setup->request == USB_REQUEST_SET_ADDRESS ) {

        pending_address = setup->value;

        control_status();

        return;

    } else if ( setup->type == USB_REQUEST_OUT_DEVICE && setup->request == USB_REQUEST_SET_CONFIGURATION ) {

        configuration = setup->value;

        ch32uf2_usb_hw_bulk_reset();

        receive_command();

        control_status();

        return;

    } else if ( setup->type == USB_REQUEST_IN_DEVICE && setup->request == USB_REQUEST_GET_CONFIGURATION ) {

        ep0[0] = configuration;
        control_data = ep0;
        control_left = 1;

    } else if ( setup->type == USB_REQUEST_IN_DEVICE && setup->request == USB_REQUEST_GET_STATUS ) {

        ep0[0] = ep0[1] = 0;
        control_data = ep0;
        control_left = 2;

    } else if ( setup->type == USB_REQUEST_IN_CLASS_INTERFACE && setup->request == USB_REQUEST_GET_MAX_LUN && setup->index == 0 ) {

        ep0[0] = 0;
        control_data = ep0;
        control_left = 1;

    } else if ( setup->type == USB_REQUEST_OUT_CLASS_INTERFACE && setup->request == USB_REQUEST_BULK_RESET && setup->index == 0 ) {

        memset(&writes, 0, sizeof(writes));

        #if CH32UF2_TEMPORARY_RESET_JUMP
            board_reset_upload();
        #endif

        ch32uf2_usb_hw_bulk_reset();

        receive_command();

        control_status();

        return;

    } else if ( setup->type == USB_REQUEST_OUT_ENDPOINT && setup->request == USB_REQUEST_CLEAR_FEATURE ) {

        ch32uf2_usb_hw_bulk_reset();

        receive_command();

        control_status();

        return;

    }

    if ( !control_data ) {

        ch32uf2_usb_hw_ep0_stall();

        return;

    }

    if ( control_left > control_requested ) {

        control_left = control_requested;

    }

    control_send();

}

void ch32uf2_usb_ep0_in_complete(void) {

    if ( control_left ) {

        control_send();

        return;

    }

    if ( pending_address ) {

        ch32uf2_usb_hw_set_address(pending_address);

        pending_address = 0;

    }

    ch32uf2_usb_hw_ep0_out();

}

void ch32uf2_usb_bulk_out_complete(uint16_t length) {

    if ( bot_state == BOT_COMMAND ) {

        if ( length != sizeof(cbw) ) {

            bot_state = BOT_RESET;
            
            return;

        }

        memcpy(&cbw, sector, sizeof(cbw));

        if ( cbw.signature != CH32UF2_MSC_CBW_SIGNATURE || cbw.lun || !cbw.length || cbw.length > 16 || (cbw.flags & 0x7f)) {

            bot_state = BOT_RESET;

            return;

        }

        scsi_command();

        return;

    }

    if ( bot_state != BOT_WRITE || !length || packet_offset + length > 512 ) {

        fail_command(BOT_STATUS_PHASE_ERROR);

        return;

    }

    packet_offset += length;

    if ( packet_offset < 512 ) {

        receive_next_write_packet();

        return;

    }

    if ( uf2_write_block(lba, sector, &writes) == CH32UF2_WRITE_FAILED || writes.aborted ) {

        // The host is still sending the WRITE(10) data phase. Drain it
        // before returning a failed CSW with the unprocessed bytes as residue.
        csw.status = BOT_STATUS_FAILED;

    } else {

        csw.residue -= 512;

    }

    ++lba;
    packet_offset = 0;

    if ( --sectors_left ) {

        receive_next_write_packet();

    } else {

        #if CH32UF2_TEMPORARY_RESET_JUMP
            if ( csw.status == BOT_STATUS_PASSED && !writes.aborted && writes.numBlocks &&
                 writes.numWritten == writes.numBlocks && !board_commit_upload() ) {

                writes.aborted = true;
                csw.status = BOT_STATUS_FAILED;

            }
        #endif

        send_status();

    }

}

void ch32uf2_usb_bulk_in_complete(void) {

    if ( bot_state == BOT_READ ) {

        if ( packet_offset < 512 ) {

            send_next_read_packet();

            return;

        }

        csw.residue -= 512;
        ++lba;
        packet_offset = 0;

        if ( --sectors_left ) {

            uf2_read_block(lba, sector);

            send_next_read_packet();

        } else {

            send_status();

        }

    } else if ( bot_state == BOT_RESPONSE ) {

        send_status();

    } else if ( bot_state == BOT_STATUS ) {

        if ( cbw.command[0] == SCSI_WRITE_10 && !writes.aborted && writes.numBlocks && writes.numWritten == writes.numBlocks ) {

            board_finish_upload();

        }

        receive_command();

    }

}

void ch32uf2_usb_init(void) {

    memset(&writes, 0, sizeof(writes));

    ch32uf2_usb_hw_init();

}

#endif
