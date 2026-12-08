/* SPDX-License-Identifier: GPL-2.0 */
/*
 * X657B panel data, read out of the stock lk.img (2022-11-21) so that a driver
 * for any of the panels LK knows can be built without vendor source.
 *
 * How it was obtained: lk.img carries four LCM_DRIVER structs; their get_params
 * and init functions were disassembled (payload is loaded at 0x48000000 and is
 * not compressed). Field offsets were confirmed against the nt36525b driver we
 * already build: LK stores vsa=2 and vbp=232 for the txd panel, which match the
 * values in that driver, so the mapping is checked, not guessed.
 *
 * pll_clock is LK's value. It is the one field whose name in LK's struct could
 * not be proven, but it agrees within a few percent with the clock computed
 * from the timings for all four panels (3 lanes, RGB888, ~60 Hz):
 *   txd 442 MHz computed / 436 in LK, hx and tm 405 / 430, nt36672d 407 / 430.
 */
#ifndef _X657B_PANEL_DATA_H_
#define _X657B_PANEL_DATA_H_

struct x657b_panel_cfg {
	const char *name;
	unsigned int width;
	unsigned int height;
	unsigned int vsa;
	unsigned int vbp;
	unsigned int vfp;
	unsigned int vact;
	unsigned int hsa;
	unsigned int hbp;
	unsigned int hfp;
	unsigned int hact;
	unsigned int pll_clock;      /* MHz, as LK sends it */
	unsigned int dsi_mode;       /* LCM_DSI_MODE_CON value LK uses */
	unsigned int physical_width_um;
	unsigned int physical_height_um;
};

enum {
	X657B_PANEL_TXD = 0,
	X657B_PANEL_HX,
	X657B_PANEL_TM,
	X657B_PANEL_NT36672D,
	X657B_PANEL_COUNT
};

static const struct x657b_panel_cfg x657b_panels[X657B_PANEL_COUNT] = {
	[X657B_PANEL_TXD] = {
		.name = "nt36525b_hdp_dsi_vdo_txd_mdt_x657b",
		.width = 720, .height = 1600,
		.vsa = 2, .vbp = 232, .vfp = 10, .vact = 1600,
		.hsa = 4, .hbp = 138, .hfp = 138, .hact = 720,
		.pll_clock = 436, .dsi_mode = 1 /* SYNC_PULSE_VDO_MODE */,
		.physical_width_um = 67000, .physical_height_um = 150000,
	},
	[X657B_PANEL_HX] = {
		.name = "nt36525b_hdp_dsi_vdo_hx_mdt_x657b",
		.width = 720, .height = 1600,
		.vsa = 2, .vbp = 254, .vfp = 10, .vact = 1600,
		.hsa = 4, .hbp = 90, .hfp = 90, .hact = 720,
		.pll_clock = 430, .dsi_mode = 3 /* BURST_VDO_MODE */,
		.physical_width_um = 67000, .physical_height_um = 150000,
	},
	[X657B_PANEL_TM] = {
		.name = "nt36525b_hdp_dsi_vdo_tm_tm_x657b",
		.width = 720, .height = 1600,
		.vsa = 2, .vbp = 254, .vfp = 10, .vact = 1600,
		.hsa = 4, .hbp = 90, .hfp = 90, .hact = 720,
		.pll_clock = 430, .dsi_mode = 3 /* BURST_VDO_MODE */,
		.physical_width_um = 67000, .physical_height_um = 150000,
	},
	[X657B_PANEL_NT36672D] = {
		.name = "nt36672d_hdp_dsi_vdo_tm_tm_x657b",
		.width = 720, .height = 1600,
		.vsa = 2, .vbp = 54, .vfp = 20, .vact = 1600,
		.hsa = 12, .hbp = 140, .hfp = 140, .hact = 720,
		.pll_clock = 430, .dsi_mode = 3 /* BURST_VDO_MODE */,
		.physical_width_um = 67000, .physical_height_um = 150000,
	},
};

#endif /* _X657B_PANEL_DATA_H_ */
