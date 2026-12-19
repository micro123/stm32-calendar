#include <zephyr/usb/usbd.h>

USBD_DEVICE_DEFINE(calendar_usb, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), 0x2fe3, 0x0004);
USBD_DESC_LANG_DEFINE(lang);
USBD_DESC_MANUFACTURER_DEFINE(manufacturer, "Zephyr Project");
USBD_DESC_PRODUCT_DEFINE(product, "STM32H743II Calendar");
USBD_DESC_SERIAL_NUMBER_DEFINE(serial_number);
USBD_DESC_CONFIG_DEFINE(description, "Calendar + MCUboot");
USBD_CONFIGURATION_DEFINE(config, 0, 250, &description);

int calendar_usb_start(void)
{
	struct usbd_context *ctx = &calendar_usb;
	int rc = usbd_add_descriptor(ctx, &lang);
	if (!rc) {
		rc = usbd_add_descriptor(ctx, &manufacturer);
	}
	if (!rc) {
		rc = usbd_add_descriptor(ctx, &product);
	}
	if (!rc) {
		rc = usbd_add_descriptor(ctx, &serial_number);
	}
	if (!rc) {
		rc = usbd_add_configuration(ctx, USBD_SPEED_FS, &config);
	}
	if (!rc) {
		rc = usbd_register_class(ctx, "cdc_acm_0", USBD_SPEED_FS, 1);
	}
	if (!rc) {
		rc = usbd_register_class(ctx, "cdc_acm_1", USBD_SPEED_FS, 1);
	}
	if (!rc) {
		rc = usbd_device_set_code_triple(ctx, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS, 2, 1);
	}
	if (!rc) {
		rc = usbd_init(ctx);
	}
	if (!rc) {
		rc = usbd_enable(ctx);
	}
	return rc;
}
