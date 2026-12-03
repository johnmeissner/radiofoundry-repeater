// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 johnmeissner (radiofoundry-repeater)
// Host test of the any-slot SFR repeater (sfrConfig_t.anySlot, core/dmr/sfrRunner.c; docs/spec/sfr.md 7) on the
// simulated DMR modem: a call on TS1 is repeated on TS2, the next call on TS2 is repeated on TS1, MS sync bursts take
// the modem's slot label, another color code never moves the slot, and the slot holds through the hang.
#include <stdio.h>
#include <string.h>
#include "dmr/sfrRunner.h"
#include "dmr/dmrData.h"
#include "dmr/call/dmr_lc.h"
#include "sim/dmr_sim_modem.h"

static int failures, checks;
#define CHECK(cond) do { checks++; if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static uint32_t now = 1000;
static const uint8_t LC1[9] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x09, 0x98, 0x7C, 0x11 };	// TG 9 from 9993233
static const uint8_t LC2[9] = { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x6D, 0x98, 0x7C, 0x12 };	// TG 3181 from 9993234

static void on_event(const dmr_event_t *ev, void *ctx)
{
	(void)ctx;
	if (ev->kind != DMR_EV_SLOT_TICK) {
		sfrRunnerEvent(&sfr_runner, ev->kind, ev->burst, now);
	}
}

static void start(uint8_t framing, uint8_t cc)
{
	sfrChannelSettings_t s = { .role = SFR_ROLE_RPT_STANDARD, .framing = framing, .inboundSlot = 0, .hangIndex = 0 };
	sfrConfig_t cfg;
	dmr_config_t mc = { .own_id = 0, .cc = (int8_t)cc, .access = DMR_ACCESS_IMPOLITE, .repeater = false };

	sim_reset();
	now = 1000;
	sfrConfigBuild(&s, cc, 0, &cfg);
	cfg.anySlot = true;
	sim_modem.start(&mc, on_event, NULL);
	sfrRunnerStart(&sfr_runner, &sim_modem, &cfg, NULL);
}

static void slots(int n)
{
	while (n-- > 0) {
		sim_slot();
		now += 30;
		sfrRunnerPoll(&sfr_runner, now);
	}
}

static uint8_t lc_sync(int8_t ts, bool ms)
{
	return ms ? DMR_SYNC_MS : (ts == 1 ? DMR_SYNC_TS1 : DMR_SYNC_TS2);
}

static void rx_lc(uint8_t kind, const uint8_t *lc, int8_t ts, uint8_t cc, bool ms)
{
	dmr_burst_t b;

	memset(&b, 0, sizeof(b));
	b.kind = kind;
	b.sync = lc_sync(ts, ms);
	b.cc = cc;
	b.ts = ts;
	b.crc_ok = true;
	b.in_step = true;
	b.lc_valid = true;
	b.len = 12;
	dmr_lc_encode_full(lc, (kind == DMR_BURST_VOICE_LC_HEADER) ? DMR_RS_MASK_VOICE_HEADER : DMR_RS_MASK_TERMINATOR,
			   b.payload);
	memcpy(b.lc, lc, 9);
	sim_rx(&b);
	slots(2);
}

static void rx_voice(uint8_t index, uint8_t seed, int8_t ts, bool ms)
{
	dmr_burst_t b;

	memset(&b, 0, sizeof(b));
	b.kind = DMR_BURST_VOICE;
	b.voice_index = index;
	b.sync = index == 0 ? lc_sync(ts, ms) : DMR_SYNC_NONE;
	b.cc = 1;
	b.ts = ts;
	b.crc_ok = true;
	b.in_step = true;
	b.len = DMR_VOICE_BYTES;
	for (int i = 0; i < DMR_VOICE_BYTES; i++) {
		b.payload[i] = (uint8_t)(seed + i);
	}
	sim_rx(&b);
	slots(2);
}

// A short call on slot ts: three headers, one superframe, the terminator
static void call(const uint8_t *lc, int8_t ts, bool ms, uint8_t seed)
{
	for (int k = 0; k < 3; k++) {
		rx_lc(DMR_BURST_VOICE_LC_HEADER, lc, ts, 1, ms);
	}
	for (uint8_t i = 0; i < 6; i++) {
		rx_voice(i, (uint8_t)(seed + i), ts, ms);
	}
	rx_lc(DMR_BURST_TERMINATOR_LC, lc, ts, 1, ms);
}

static unsigned voice_on_air(unsigned from, int8_t ts)
{
	unsigned n = 0;

	for (unsigned i = from; i < sim.air_count; i++) {
		n += sim.air[i].kind == DMR_BURST_VOICE && sim.air[i].ts == ts;
	}
	return n;
}

static void test_both_slots(void)
{
	start(SFR_FRAMING_TS, 1);
	slots(2);

	// A call on TS1: repeated on TS2 with the TS2 direct mode sync
	call(LC1, 1, false, 0x10);
	CHECK(sfr_runner.eng.cfg.inboundSlot == 0);
	CHECK(sim.first_ts == 2);
	CHECK(voice_on_air(0, 2) == 6);
	for (unsigned i = 0; i < sim.air_count; i++) {
		CHECK(sim.air[i].ts == 2 && (sim.air[i].kind == DMR_BURST_EMPTY || sim.air[i].sync == DMR_SYNC_TS2));
	}
	slots(60);	// the hang, then unkeyed
	CHECK(!sim.tx_active);

	// The next call, on TS2: repeated on TS1 with the TS1 sync, another talk group too
	unsigned from = sim.air_count;
	call(LC2, 2, false, 0x40);
	CHECK(sfr_runner.eng.cfg.inboundSlot == 1);
	CHECK(sim.last_ts == 1);
	CHECK(voice_on_air(from, 1) == 6);
	for (unsigned i = from; i < sim.air_count; i++) {
		if (sim.air[i].kind != DMR_BURST_EMPTY) {
			CHECK(sim.air[i].sync == DMR_SYNC_TS1);
		}
	}
	CHECK(sfr_runner.stats.slot_picks == 1);
	slots(60);
	CHECK(!sim.tx_active);
}

static void test_ms_framing_and_hang(void)
{
	start(SFR_FRAMING_MS, 1);
	slots(2);

	// MS sync: the slot is the modem's label. A call on TS2 goes out on TS1 with MS sync
	call(LC1, 2, true, 0x20);
	CHECK(sfr_runner.eng.cfg.inboundSlot == 1);
	CHECK(sim.first_ts == 1);
	CHECK(voice_on_air(0, 1) == 6);

	// In the hang the slot holds: a burst on the outbound slot (ours) doesn't move it
	CHECK(sim.tx_active);
	rx_lc(DMR_BURST_VOICE_LC_HEADER, LC2, 1, 1, true);
	CHECK(sfr_runner.eng.cfg.inboundSlot == 1);
	slots(60);
	CHECK(!sim.tx_active);

	// Another color code never moves it, idle or not
	rx_lc(DMR_BURST_VOICE_LC_HEADER, LC2, 1, 7, true);
	CHECK(sfr_runner.eng.cfg.inboundSlot == 1);
	CHECK(!sim.tx_active);
}

static void test_fixed_slot_unchanged(void)
{
	sfrChannelSettings_t s = { .role = SFR_ROLE_RPT_STANDARD, .framing = SFR_FRAMING_TS };
	sfrConfig_t cfg;

	sfrConfigBuild(&s, 1, 0, &cfg);
	CHECK(!cfg.anySlot);	// a channel's role stays on its slot unless the caller asks
	start(SFR_FRAMING_TS, 1);
	sfr_runner.eng.cfg.anySlot = false;
	slots(2);
	call(LC1, 2, false, 0x30);	// TS2 heard by a TS1 repeater: not repeated
	CHECK(sfr_runner.eng.cfg.inboundSlot == 0);
	CHECK(voice_on_air(0, 1) == 0 && voice_on_air(0, 2) == 0);
}

int main(void)
{
	test_both_slots();
	test_ms_framing_and_hang();
	test_fixed_slot_unchanged();
	printf("sfrAnySlotTest: %d checks, %d failures\n", checks, failures);
	return failures != 0;
}
