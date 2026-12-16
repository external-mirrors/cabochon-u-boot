// SPDX-License-Identifier: GPL-2.0+
/* coreboot leaves framebuffer address, overlay and backlight to payload */

#include <cb_sysinfo.h>
#include <asm/io.h>
#include <dm/device.h>
#include <linux/bitops.h>

#define MT8186_GPIO_BASE	0x10005000
#define GPIO_DOUT_SET(pin)	(MT8186_GPIO_BASE + 0x104 + (pin) / 32 * 0x10)

/* Already configured as GPIO outputs by coreboot */
#define GPIO_BL_PWM		97
#define GPIO_BL_EN		152

#define MT8186_OVL0_BASE	0x14005000
#define OVL_EN			(MT8186_OVL0_BASE + 0x00c)
#define OVL_L0_ADDR		(MT8186_OVL0_BASE + 0xf40)

void coreboot_fb_start(ulong fb)
{
	if (!of_machine_is_compatible("mediatek,mt8186"))
		return;

	writel(fb, OVL_L0_ADDR);
	writel(1, OVL_EN);

	writel(BIT(GPIO_BL_PWM % 32), GPIO_DOUT_SET(GPIO_BL_PWM));
	writel(BIT(GPIO_BL_EN % 32), GPIO_DOUT_SET(GPIO_BL_EN));
}
