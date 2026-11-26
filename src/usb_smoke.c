#include <stddef.h>

#include <libopencm3/cm3/systick.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/usb/cdc.h>
#include <libopencm3/usb/usbd.h>

enum { PACKET = 64, EP_RX = 1, EP_TX = 0x81, EP_STATUS = 0x82 };

static const struct usb_device_descriptor device = {
    .bLength = USB_DT_DEVICE_SIZE,
    .bDescriptorType = USB_DT_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = USB_CLASS_CDC,
    .bMaxPacketSize0 = PACKET,
    // pid.codes shared development ID, for private bench tests only.
    .idVendor = 0x1209,
    .idProduct = 0x0001,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .bNumConfigurations = 1,
};

static const struct usb_endpoint_descriptor notify = {
    .bLength = USB_DT_ENDPOINT_SIZE,
    .bDescriptorType = USB_DT_ENDPOINT,
    .bEndpointAddress = EP_STATUS,
    .bmAttributes = USB_ENDPOINT_ATTR_INTERRUPT,
    .wMaxPacketSize = 16,
    .bInterval = 10,
};

static const struct usb_endpoint_descriptor bulk[] = {
    { USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, EP_RX, USB_ENDPOINT_ATTR_BULK, PACKET, 0, NULL, 0 },
    { USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, EP_TX, USB_ENDPOINT_ATTR_BULK, PACKET, 0, NULL, 0 },
};

// CDC functional descriptors, in wire order: header, call management, ACM, union.
static const uint8_t functions[] = {
    5, CS_INTERFACE, USB_CDC_TYPE_HEADER, 0x10, 0x01,
    5, CS_INTERFACE, USB_CDC_TYPE_CALL_MANAGEMENT, 0, 1,
    4, CS_INTERFACE, USB_CDC_TYPE_ACM, 2,
    5, CS_INTERFACE, USB_CDC_TYPE_UNION, 0, 1,
};

static const struct usb_interface_descriptor communication = {
    .bLength = USB_DT_INTERFACE_SIZE,
    .bDescriptorType = USB_DT_INTERFACE,
    .bInterfaceNumber = 0,
    .bNumEndpoints = 1,
    .bInterfaceClass = USB_CLASS_CDC,
    .bInterfaceSubClass = USB_CDC_SUBCLASS_ACM,
    .endpoint = &notify,
    .extra = functions,
    .extralen = sizeof functions,
};

static const struct usb_interface_descriptor data = {
    .bLength = USB_DT_INTERFACE_SIZE,
    .bDescriptorType = USB_DT_INTERFACE,
    .bInterfaceNumber = 1,
    .bNumEndpoints = 2,
    .bInterfaceClass = USB_CLASS_DATA,
    .endpoint = bulk,
};

static const struct usb_interface interfaces[] = {
    { .num_altsetting = 1, .altsetting = &communication },
    { .num_altsetting = 1, .altsetting = &data },
};

static const struct usb_config_descriptor configuration = {
    .bLength = USB_DT_CONFIGURATION_SIZE,
    .bDescriptorType = USB_DT_CONFIGURATION,
    .bNumInterfaces = 2,
    .bConfigurationValue = 1,
    .bmAttributes = 0x80,
    .bMaxPower = 50,
    .interface = interfaces,
};

static const char *strings[] = { "AD9954 bench", "STM32F103 USB Smoke" };
static uint8_t control_buffer[128];
static uint8_t line_coding[] = { 0x00, 0xc2, 0x01, 0x00, 0, 0, 8 };

static enum usbd_request_return_codes handle_cdc(
    usbd_device *dev, struct usb_setup_data *request, uint8_t **buffer,
    uint16_t *length, void (**complete)(usbd_device *, struct usb_setup_data *))
{
    (void)dev;
    (void)complete;

    if (request->wIndex != 0) {
        return USBD_REQ_NOTSUPP;
    }
    switch (request->bRequest) {
    case USB_CDC_REQ_SET_CONTROL_LINE_STATE:
        return USBD_REQ_HANDLED;
    case USB_CDC_REQ_SET_LINE_CODING:
        if (*length != sizeof line_coding) {
            return USBD_REQ_NOTSUPP;
        }
        for (unsigned i = 0; i < sizeof line_coding; ++i) {
            line_coding[i] = (*buffer)[i];
        }
        return USBD_REQ_HANDLED;
    case USB_CDC_REQ_GET_LINE_CODING:
        *buffer = line_coding;
        *length = sizeof line_coding;
        return USBD_REQ_HANDLED;
    default:
        return USBD_REQ_NOTSUPP;
    }
}

static void drain_rx(usbd_device *dev, uint8_t endpoint)
{
    uint8_t packet[PACKET];
    (void)usbd_ep_read_packet(dev, endpoint, packet, sizeof packet);
}

static void configured(usbd_device *dev, uint16_t value)
{
    if (value == 1) {
        usbd_ep_setup(dev, EP_RX, USB_ENDPOINT_ATTR_BULK, PACKET, drain_rx);
        usbd_ep_setup(dev, EP_TX, USB_ENDPOINT_ATTR_BULK, PACKET, NULL);
        usbd_ep_setup(dev, EP_STATUS, USB_ENDPOINT_ATTR_INTERRUPT, 16, NULL);
        usbd_register_control_callback(dev, USB_REQ_TYPE_CLASS | USB_REQ_TYPE_INTERFACE,
            USB_REQ_TYPE_TYPE | USB_REQ_TYPE_RECIPIENT, handle_cdc);
    }
}

int main(void)
{
    // Force a disconnect on reset even with the reference board's fixed D+ pull-up.
    rcc_periph_clock_enable(RCC_GPIOA);
    gpio_clear(GPIOA, GPIO12);
    gpio_set_mode(GPIOA, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, GPIO12);
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);
    systick_set_clocksource(STK_CSR_CLKSOURCE_AHB);
    systick_set_reload(7200000 - 1);
    systick_clear();
    systick_counter_enable();
    while (!systick_get_countflag()) {}
    systick_counter_disable();
    gpio_set_mode(GPIOA, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOAT, GPIO12);

    usbd_device *dev = usbd_init(&st_usbfs_v1_usb_driver, &device, &configuration,
        strings, sizeof strings / sizeof strings[0], control_buffer, sizeof control_buffer);
    usbd_register_set_config_callback(dev, configured);
    for (;;) {
        usbd_poll(dev);
    }
}
