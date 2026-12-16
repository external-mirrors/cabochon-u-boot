// SPDX-License-Identifier: GPL-2.0+

#include <cb_sysinfo.h>
#include <asm/io.h>
#include <dm/device.h>
#include <linux/bitops.h>
#include <linux/kernel.h>

#define GPIO_BASE		0x10005000UL
#define GPIO_DOUT_SET(pin)	(GPIO_BASE + 0x104 + (pin) / 32 * 0x10)

#define OVL_EN			0x00c
#define OVL_L0_ADDR		0xf40
#define OVL_2L_EN		0x100c

struct mtk_display {
	const char *compatible;
	ulong ovl_base;
	bool has_ovl_2l;
	u8 gpio_bl_pwm;
	u8 gpio_bl_en;
};

static const struct mtk_display displays[] = {
	{ "mediatek,mt8186", 0x14005000, false, 97, 152 },
	{ "mediatek,mt8195", 0x1c000000, true, 97, 82 },
};

void coreboot_fb_start(ulong fb)
{
	const struct mtk_display *disp;
	int i;

	for (i = 0; i < ARRAY_SIZE(displays); i++) {
		disp = &displays[i];
		if (!of_machine_is_compatible(disp->compatible))
			continue;

		// Write the framebuffer address
		writel(fb, disp->ovl_base + OVL_L0_ADDR);
		writel(1, disp->ovl_base + OVL_EN);
		if (disp->has_ovl_2l)
			writel(1, disp->ovl_base + OVL_2L_EN);

		// Set backlight GPIOs high
		writel(BIT(disp->gpio_bl_pwm % 32),
		       GPIO_DOUT_SET(disp->gpio_bl_pwm));
		writel(BIT(disp->gpio_bl_en % 32),
		       GPIO_DOUT_SET(disp->gpio_bl_en));
		return;
	}
}
