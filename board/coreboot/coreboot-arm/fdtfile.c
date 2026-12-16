// SPDX-License-Identifier: GPL-2.0+
/* Pick devicetree for the OS using board name, revision and SKU */

#include <cb_sysinfo.h>
#include <env.h>
#include <log.h>
#include <stdio.h>
#include <vsprintf.h>
#include <linux/ctype.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include "fdtfile.h"

#define ID_UNDEFINED	(~0U)
#define CORSOLA(name)	"mediatek/mt8186-corsola-" name ".dtb"
#define CHERRY(name)	"mediatek/mt8195-cherry-" name ".dtb"

/* Only compatibles which match a single devicetree */
static const struct {
	const char *compatible;
	const char *fdtfile;
} boards[] = {
	{ "google,chinchou-sku0", CORSOLA("chinchou-sku0") },
	{ "google,chinchou-sku2", CORSOLA("chinchou-sku0") },
	{ "google,chinchou-sku4", CORSOLA("chinchou-sku0") },
	{ "google,chinchou-sku5", CORSOLA("chinchou-sku0") },
	{ "google,chinchou-sku1", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku3", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku6", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku7", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku17", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku20", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku22", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku23", CORSOLA("chinchou-sku1") },
	{ "google,chinchou-sku16", CORSOLA("chinchou-sku16") },
	{ "google,chinchou-sku18", CORSOLA("chinchou-sku16") },
	{ "google,chinchou-sku19", CORSOLA("chinchou-sku16") },
	{ "google,chinchou-sku21", CORSOLA("chinchou-sku16") },
	{ "google,steelix-sku393216", CORSOLA("magneton-sku393216") },
	{ "google,steelix-sku393219", CORSOLA("magneton-sku393216") },
	{ "google,steelix-sku393217", CORSOLA("magneton-sku393217") },
	{ "google,steelix-sku393220", CORSOLA("magneton-sku393217") },
	{ "google,steelix-sku393218", CORSOLA("magneton-sku393218") },
	{ "google,steelix-sku393221", CORSOLA("magneton-sku393218") },
	{ "google,ponyta-sku0", CORSOLA("ponyta-sku0") },
	{ "google,ponyta-sku1", CORSOLA("ponyta-sku1") },
	{ "google,steelix-sku196608", CORSOLA("rusty-sku196608") },
	{ "google,steelix-sku196609", CORSOLA("rusty-sku196608") },
	{ "google,squirtle", CORSOLA("squirtle") },
	{ "google,starmie-sku0", CORSOLA("starmie-sku0") },
	{ "google,starmie-sku2", CORSOLA("starmie-sku0") },
	{ "google,starmie-sku3", CORSOLA("starmie-sku0") },
	{ "google,starmie-sku1", CORSOLA("starmie-sku1") },
	{ "google,starmie-sku4", CORSOLA("starmie-sku1") },
	{ "google,steelix-sku131072", CORSOLA("steelix-sku131072") },
	{ "google,steelix-sku131073", CORSOLA("steelix-sku131073") },
	{ "google,tentacruel-sku327681", CORSOLA("tentacool-sku327681") },
	{ "google,tentacruel-sku327683", CORSOLA("tentacool-sku327683") },
	{ "google,tentacruel-sku262144", CORSOLA("tentacruel-sku262144") },
	{ "google,tentacruel-sku262145", CORSOLA("tentacruel-sku262144") },
	{ "google,tentacruel-sku262146", CORSOLA("tentacruel-sku262144") },
	{ "google,tentacruel-sku262147", CORSOLA("tentacruel-sku262144") },
	{ "google,tentacruel-sku262148", CORSOLA("tentacruel-sku262148") },
	{ "google,tentacruel-sku262149", CORSOLA("tentacruel-sku262148") },
	{ "google,tentacruel-sku262150", CORSOLA("tentacruel-sku262148") },
	{ "google,tentacruel-sku262151", CORSOLA("tentacruel-sku262148") },
	{ "google,voltorb", CORSOLA("voltorb") },
	{ "google,dojo", CHERRY("dojo-r1") },
	{ "google,tomato-rev1", CHERRY("tomato-r1") },
	{ "google,tomato-rev2", CHERRY("tomato-r2") },
	{ "google,tomato-rev3", CHERRY("tomato-r3") },
	{ "google,tomato-rev4", CHERRY("tomato-r3") },
};

static bool try_fdtfile(const char *compatible)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(boards); i++) {
		if (strcmp(boards[i].compatible, compatible))
			continue;

		printf("FDT:   %s (%s)\n", boards[i].fdtfile, compatible);
		env_set("fdtfile", boards[i].fdtfile);
		return true;
	}

	return false;
}

void coreboot_set_fdtfile(void)
{
	const struct cb_mainboard *mb = lib_sysinfo.mainboard;
	u32 rev = lib_sysinfo.board_id;
	u32 sku = lib_sysinfo.sku_id;
	char name[64], compatible[96];
	char *p;

	if (!mb || env_get("fdtfile"))
		return;

	/* Same names and order as in coreboot's FIT code */
	snprintf(name, sizeof(name), "%s,%s",
		 (const char *)mb->strings + mb->vendor_idx,
		 (const char *)mb->strings + mb->part_number_idx);
	for (p = name; *p; p++)
		*p = *p == '_' || *p == ' ' ? '-' : tolower(*p);

	if (rev != ID_UNDEFINED && sku != ID_UNDEFINED) {
		snprintf(compatible, sizeof(compatible), "%s-rev%u-sku%u",
			 name, rev, sku);
		if (try_fdtfile(compatible))
			return;
	}

	if (rev != ID_UNDEFINED) {
		snprintf(compatible, sizeof(compatible), "%s-rev%u", name, rev);
		if (try_fdtfile(compatible))
			return;
	}

	if (sku != ID_UNDEFINED) {
		snprintf(compatible, sizeof(compatible), "%s-sku%u", name, sku);
		if (try_fdtfile(compatible))
			return;
	}

	if (!try_fdtfile(name))
		printf("FDT:   built-in, no match for %s rev %d sku %d\n",
		       name, (int)rev, (int)sku);
}
