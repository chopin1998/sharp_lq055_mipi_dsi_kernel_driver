// SPDX-License-Identifier: GPL-2.0-only
// Sharp LCY-W-14702 pp. 16-20, MYIR J5 adapter. TPS65132W EEPROM preprogrammed.
#include <linux/delay.h>
#include <linux/backlight.h>
#include <linux/i2c.h>
static bool bench;
module_param(bench, bool, 0444);
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of.h>
#include <drm/drm_connector.h>
#include <drm/drm_modes.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_panel.h>

struct sharp {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct gpio_desc *vddi, *bias, *reset;
	bool ready;
	bool verified;
	struct backlight_device *light;
};
#define ctx(p) container_of(p, struct sharp, panel)

static void power_off(struct sharp *s)
{
	s->ready = false;
	gpiod_set_value_cansleep(s->bias, 0);
	dev_info(&s->dsi->dev, "bias raw=%d\n", gpiod_get_raw_value_cansleep(s->bias));
	msleep(10);
	gpiod_set_value_cansleep(s->reset, 1); /* active low */
	dev_info(&s->dsi->dev, "reset raw=%d\n", gpiod_get_raw_value_cansleep(s->reset));
	msleep(10);
	gpiod_set_value_cansleep(s->vddi, 0);
	dev_info(&s->dsi->dev, "vddi raw=%d\n", gpiod_get_raw_value_cansleep(s->vddi));
}

static int send_cmd(struct sharp *s, const u8 *buf, size_t n)
{
	ssize_t r = mipi_dsi_dcs_write_buffer(s->dsi, buf, n);

	if (bench)
		dev_info(&s->dsi->dev, "DCS %02x result=%zd\n", buf[0], r);
	if (r < 0)
		dev_err(&s->dsi->dev, "DCS %02x failed: %zd\n", buf[0], r);
	return r < 0 ? r : 0;
}
#define TX(...) send_cmd(s, (const u8[]){__VA_ARGS__}, sizeof((u8[]){__VA_ARGS__}))

/* MYIR J5 board: TPS65132W on I2C4. Never write its EEPROM. */
static bool sharp_check_bias(struct sharp *s)
{
	static const u8 regs[] = { 0, 1, 3 };
	static const u8 expected[] = { 0x12, 0x10, 0x43 };
	struct i2c_adapter *bus = i2c_get_adapter(4);
	struct i2c_client *client;
	bool ok = false;
	int i, value;

	if (!bus)
		return false;
	client = i2c_new_dummy_device(bus, 0x3e);
	if (IS_ERR(client))
		goto out;
	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		value = i2c_smbus_read_byte_data(client, regs[i]);
		if (value != expected[i]) {
			dev_warn(&s->dsi->dev, "bias reg %#x returned %d\n", regs[i], value);
			goto release;
		}
	}
	ok = true;
release:
	i2c_unregister_device(client);
out:
	i2c_put_adapter(bus);
	return ok;
}

/* Sleep Out has completed. Read in command mode before the video stream. */
static bool sharp_check_panel(struct sharp *s)
{
	int i, ret;
	u8 mode;

	for (i = 0; i < 3; i++) {
		mode = 0;
		ret = mipi_dsi_dcs_read(s->dsi, 0x0a, &mode, 1);
		dev_info(&s->dsi->dev, "DCS power ret=%d mode=0x%02x\n", ret, mode);
		if (ret == 1 && (mode == 0x98 || mode == 0x9c))
			return true;
		msleep(10);
	}
	return false;
}

static int sharp_prepare(struct drm_panel *p)
{
	struct sharp *s = ctx(p);
	int ret;

	gpiod_set_value_cansleep(s->reset, 1);
	dev_info(&s->dsi->dev, "reset raw=%d\n", gpiod_get_raw_value_cansleep(s->reset));
	msleep(500);
	gpiod_set_value_cansleep(s->vddi, 1);
	dev_info(&s->dsi->dev, "vddi raw=%d\n", gpiod_get_raw_value_cansleep(s->vddi));
	msleep(20);
	gpiod_set_value_cansleep(s->reset, 0);
	dev_info(&s->dsi->dev, "reset raw=%d\n", gpiod_get_raw_value_cansleep(s->reset));
	msleep(100);
	gpiod_set_value_cansleep(s->reset, 1);
	dev_info(&s->dsi->dev, "reset raw=%d\n", gpiod_get_raw_value_cansleep(s->reset));
	msleep(5);
	gpiod_set_value_cansleep(s->reset, 0);
	dev_info(&s->dsi->dev, "reset raw=%d\n", gpiod_get_raw_value_cansleep(s->reset));
	msleep(2);
	gpiod_set_value_cansleep(s->bias, 1);
	dev_info(&s->dsi->dev, "bias raw=%d\n", gpiod_get_raw_value_cansleep(s->bias));
	msleep(20);
	ret = TX(0xff, 0x00);
	if (!ret)
		ret = TX(0xfb, 0x01);
	if (ret)
		goto fail;
	msleep(25);
	ret = TX(0xff, 0x00);
	if (!ret)
		ret = TX(0xd3, 0x08);
	if (!ret)
		ret = TX(0xd4, 0x0e);
	if (ret)
		goto fail;
	msleep(100); /* >120 ms since reset release, sec 6-4 */
	ret = TX(0x11);
	if (ret)
		goto fail;
	msleep(125);
	s->verified = !bench && sharp_check_bias(s) && sharp_check_panel(s);
	if (!s->verified)
		dev_warn(&s->dsi->dev, "backlight inhibited: bench or handshake failed\n");
	s->ready = true;
	return 0;
fail:
	power_off(s);
	return ret;
}

static int sharp_enable(struct drm_panel *p)
{
	struct sharp *s = ctx(p);
	int ret;

	if (!s->ready)
		return -EIO;
	ret = TX(0x29);
	msleep(50);
	if (!ret)
		ret = TX(0x51, 0x00, 0xff);
	if (!ret)
		ret = TX(0x53, 0x2c);
	if (!ret)
		ret = TX(0x55, 0x00);
	if (!ret && s->verified) {
		int err = backlight_device_set_brightness(s->light, 11);

		if (!err)
			err = backlight_enable(s->light);
		if (err) {
			backlight_disable(s->light);
			dev_err(&s->dsi->dev, "backlight error %d\n", err);
		} else {
			dev_info(&s->dsi->dev, "bias and panel verified, backlight 11\n");
		}
	}
	if (ret) {
		TX(0x28);
		TX(0x10);
		msleep(125);
	}
	return ret;
}

static int sharp_disable(struct drm_panel *p)
{
	struct sharp *s = ctx(p);

	backlight_disable(s->light);
	s->verified = false;
	TX(0x53, 0x00);
	msleep(5);
	TX(0x28);
	TX(0x10);
	msleep(125);
	return 0;
}

static int sharp_unprepare(struct drm_panel *p)
{
	struct sharp *s = ctx(p);

	TX(0xff, 0x00);
	msleep(5);
	power_off(s);
	return 0;
}

static int sharp_modes(struct drm_panel *p, struct drm_connector *c)
{
	static const struct drm_display_mode mode = {
		.clock = 132000,
		.hdisplay = 1080, .hsync_start = 1108, .hsync_end = 1116, .htotal = 1132,
		.vdisplay = 1920, .vsync_start = 1934, .vsync_end = 1936, .vtotal = 1942,
		.flags = DRM_MODE_FLAG_NHSYNC | DRM_MODE_FLAG_NVSYNC,
		.type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED,
	};
	struct drm_display_mode *m = drm_mode_duplicate(c->dev, &mode);

	if (!m)
		return -ENOMEM;
	drm_mode_set_name(m);
	drm_mode_probed_add(c, m);
	c->display_info.width_mm = 68;
	c->display_info.height_mm = 122;
	return 1;
}

static const struct drm_panel_funcs ops = {
	.prepare = sharp_prepare, .enable = sharp_enable,
	.disable = sharp_disable, .unprepare = sharp_unprepare,
	.get_modes = sharp_modes,
};

static int sharp_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct sharp *s = devm_kzalloc(dev, sizeof(*s), GFP_KERNEL);
	int ret;

	if (!s)
		return -ENOMEM;
	s->dsi = dsi;
	mipi_dsi_set_drvdata(dsi, s);
	s->reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(s->reset))
		return PTR_ERR(s->reset);
	s->bias = devm_gpiod_get(dev, "bias", GPIOD_OUT_LOW);
	if (IS_ERR(s->bias))
		return PTR_ERR(s->bias);
	s->vddi = devm_gpiod_get(dev, "vddi", GPIOD_OUT_LOW);
	if (IS_ERR(s->vddi))
		return PTR_ERR(s->vddi);
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_BURST |
			  MIPI_DSI_MODE_LPM;
	drm_panel_init(&s->panel, dev, &ops, DRM_MODE_CONNECTOR_DSI);
	ret = drm_panel_of_backlight(&s->panel);
	if (ret)
		return ret;
	s->light = s->panel.backlight;
	if (!s->light || s->light->props.max_brightness != 255)
		return -ENODEV;
	/* Keep DRM from enabling the backlight without a verified panel. */
	s->panel.backlight = NULL;
	ret = backlight_disable(s->light);
	if (ret)
		return ret;
	ret = backlight_device_set_brightness(s->light, 0);
	if (ret)
		return ret;
	drm_panel_add(&s->panel);
	ret = mipi_dsi_attach(dsi);
	if (ret)
		drm_panel_remove(&s->panel);
	return ret;
}

static void sharp_remove(struct mipi_dsi_device *dsi)
{
	struct sharp *s = mipi_dsi_get_drvdata(dsi);

	drm_panel_disable(&s->panel);
	drm_panel_unprepare(&s->panel);
	mipi_dsi_detach(dsi);
	drm_panel_remove(&s->panel);
}

static const struct of_device_id sharp_ids[] = {
	{ .compatible = "sharp,lq055t3sx02z" }, {}
};
MODULE_DEVICE_TABLE(of, sharp_ids);
static struct mipi_dsi_driver sharp_driver = {
	.driver = { .name = "panel-sharp-lq055", .of_match_table = sharp_ids },
	.probe = sharp_probe, .remove = sharp_remove,
};
module_mipi_dsi_driver(sharp_driver);
MODULE_LICENSE("GPL");
