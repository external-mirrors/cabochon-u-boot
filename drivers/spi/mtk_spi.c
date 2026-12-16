// SPDX-License-Identifier: GPL-2.0+

#include <clk.h>
#include <dm.h>
#include <errno.h>
#include <spi.h>
#include <asm/io.h>
#include <dm/device_compat.h>
#include <linux/bitfield.h>
#include <linux/bitops.h>
#include <linux/iopoll.h>

#define SPI_CFG0			0x00
#define  SPI_CFG0_CS_HOLD		GENMASK(15, 0)
#define  SPI_CFG0_CS_SETUP		GENMASK(31, 16)
#define SPI_CFG1			0x04
#define  SPI_CFG1_CS_IDLE		GENMASK(7, 0)
#define  SPI_CFG1_PACKET_LOOP		GENMASK(15, 8)
#define  SPI_CFG1_PACKET_LENGTH		GENMASK(28, 16)
#define  SPI_CFG1_TICK_DLY		GENMASK(31, 29)
#define SPI_TX_DATA			0x10
#define SPI_RX_DATA			0x14
#define SPI_CMD				0x18
#define  SPI_CMD_ACT			BIT(0)
#define  SPI_CMD_RESUME			BIT(1)
#define  SPI_CMD_RST			BIT(2)
#define  SPI_CMD_PAUSE_EN		BIT(4)
#define  SPI_CMD_CPHA			BIT(8)
#define  SPI_CMD_CPOL			BIT(9)
#define  SPI_CMD_TXMSBF			BIT(12)
#define  SPI_CMD_RXMSBF			BIT(13)
#define  SPI_CMD_FINISH_IE		BIT(16)
#define  SPI_CMD_PAUSE_IE		BIT(17)
#define SPI_STATUS0			0x1c
#define  SPI_STATUS0_DONE		GENMASK(1, 0)
#define SPI_STATUS1			0x20
#define  SPI_STATUS1_IDLE		BIT(0)
#define SPI_PAD_SEL			0x24
#define SPI_CFG2			0x28
#define  SPI_CFG2_SCK_LOW		GENMASK(15, 0)
#define  SPI_CFG2_SCK_HIGH		GENMASK(31, 16)

#define MTK_SPI_FIFO_SIZE		32
#define MTK_SPI_TIMEOUT_US		1000000

struct mtk_spi_priv {
	void __iomem *base;
	ulong clk_rate;
	bool paused;
};

static void mtk_spi_reset(struct mtk_spi_priv *priv)
{
	clrbits_le32(priv->base + SPI_CMD, SPI_CMD_PAUSE_EN);
	setbits_le32(priv->base + SPI_CMD, SPI_CMD_RST);
	clrbits_le32(priv->base + SPI_CMD, SPI_CMD_RST);
	priv->paused = false;
}

static int mtk_spi_fifo_xfer(struct mtk_spi_priv *priv, const u8 *out, u8 *in,
			     uint len)
{
	u32 val;
	uint i;
	int ret;

	clrsetbits_le32(priv->base + SPI_CFG1,
			SPI_CFG1_PACKET_LENGTH | SPI_CFG1_PACKET_LOOP,
			FIELD_PREP(SPI_CFG1_PACKET_LENGTH, len - 1));

	// Full-duplex, needs TX data to receive
	for (i = 0, val = 0; i < len; i++) {
		val |= (out ? out[i] : 0) << (i % 4 * 8);
		if (i % 4 == 3 || i == len - 1) {
			writel(val, priv->base + SPI_TX_DATA);
			val = 0;
		}
	}

	setbits_le32(priv->base + SPI_CMD,
		     priv->paused ? SPI_CMD_RESUME : SPI_CMD_ACT);
	priv->paused = true;

	ret = readl_poll_timeout(priv->base + SPI_STATUS1, val,
				 val & SPI_STATUS1_IDLE, MTK_SPI_TIMEOUT_US);
	if (ret)
		return ret;
	ret = readl_poll_timeout(priv->base + SPI_STATUS0, val,
				 val & SPI_STATUS0_DONE, MTK_SPI_TIMEOUT_US);
	if (ret)
		return ret;

	for (i = 0; in && i < len; i++) {
		if (i % 4 == 0)
			val = readl(priv->base + SPI_RX_DATA);
		in[i] = val >> (i % 4 * 8);
	}

	return 0;
}

static int mtk_spi_xfer(struct udevice *dev, unsigned int bitlen,
			const void *dout, void *din, unsigned long flags)
{
	struct mtk_spi_priv *priv = dev_get_priv(dev->parent);
	uint len = bitlen / 8;
	const u8 *out = dout;
	u8 *in = din;
	int ret = 0;

	if (bitlen % 8)
		return -EINVAL;

	if (flags & SPI_XFER_BEGIN) {
		mtk_spi_reset(priv);
		setbits_le32(priv->base + SPI_CMD, SPI_CMD_PAUSE_EN);
	}

	while (len) {
		uint now = min(len, (uint)MTK_SPI_FIFO_SIZE);

		ret = mtk_spi_fifo_xfer(priv, out, in, now);
		if (ret) {
			dev_err(dev->parent, "transfer timed out\n");
			break;
		}
		if (out)
			out += now;
		if (in)
			in += now;
		len -= now;
	}

	if (ret || flags & SPI_XFER_END)
		mtk_spi_reset(priv);

	return ret;
}

static int mtk_spi_set_speed(struct udevice *bus, uint hz)
{
	struct mtk_spi_priv *priv = dev_get_priv(bus);
	u32 sck, cs;

	if (!hz)
		return -EINVAL;

	sck = DIV_ROUND_UP(DIV_ROUND_UP(priv->clk_rate, hz), 2);
	sck = min(sck, 0x8000U);
	cs = sck * 2;

	writel(FIELD_PREP(SPI_CFG2_SCK_LOW, sck - 1) |
	       FIELD_PREP(SPI_CFG2_SCK_HIGH, sck - 1), priv->base + SPI_CFG2);
	writel(FIELD_PREP(SPI_CFG0_CS_HOLD, cs - 1) |
	       FIELD_PREP(SPI_CFG0_CS_SETUP, cs - 1), priv->base + SPI_CFG0);
	clrsetbits_le32(priv->base + SPI_CFG1,
			SPI_CFG1_CS_IDLE | SPI_CFG1_TICK_DLY,
			FIELD_PREP(SPI_CFG1_CS_IDLE, min(cs - 1, 0xffU)));

	return 0;
}

static int mtk_spi_set_mode(struct udevice *bus, uint mode)
{
	struct mtk_spi_priv *priv = dev_get_priv(bus);
	u32 cmd = SPI_CMD_FINISH_IE | SPI_CMD_PAUSE_IE;

	if (mode & SPI_CPHA)
		cmd |= SPI_CMD_CPHA;
	if (mode & SPI_CPOL)
		cmd |= SPI_CMD_CPOL;
	if (!(mode & SPI_LSB_FIRST))
		cmd |= SPI_CMD_TXMSBF | SPI_CMD_RXMSBF;

	writel(cmd, priv->base + SPI_CMD);

	return 0;
}

static int mtk_spi_probe(struct udevice *dev)
{
	struct mtk_spi_priv *priv = dev_get_priv(dev);
	struct clk sel_clk, spi_clk;
	int ret;

	priv->base = dev_read_addr_ptr(dev);
	if (!priv->base)
		return -EINVAL;

	ret = clk_get_by_name(dev, "sel-clk", &sel_clk);
	if (ret)
		return ret;
	ret = clk_get_by_name(dev, "spi-clk", &spi_clk);
	if (ret)
		return ret;

	ret = clk_enable(&sel_clk);
	if (ret)
		return ret;
	ret = clk_enable(&spi_clk);
	if (ret)
		return ret;

	priv->clk_rate = clk_get_rate(&sel_clk);
	if (!priv->clk_rate || IS_ERR_VALUE(priv->clk_rate))
		return -EINVAL;

	writel(dev_read_u32_default(dev, "mediatek,pad-select", 0),
	       priv->base + SPI_PAD_SEL);
	mtk_spi_reset(priv);

	return 0;
}

static const struct dm_spi_ops mtk_spi_ops = {
	.xfer		= mtk_spi_xfer,
	.set_speed	= mtk_spi_set_speed,
	.set_mode	= mtk_spi_set_mode,
};

static const struct udevice_id mtk_spi_ids[] = {
	{ .compatible = "mediatek,mt6765-spi" },
	{ }
};

U_BOOT_DRIVER(mtk_spi) = {
	.name		= "mtk_spi",
	.id		= UCLASS_SPI,
	.of_match	= mtk_spi_ids,
	.ops		= &mtk_spi_ops,
	.priv_auto	= sizeof(struct mtk_spi_priv),
	.probe		= mtk_spi_probe,
};
