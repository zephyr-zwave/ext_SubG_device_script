/*
 * Copyright (c) 2026-2027 Yago Fontoura do Rosario <yago.rosario@hotmail.com.br>
 * SPDX-License-Identifier: Apache-2.0
 */
/**
 * @file
 * @brief Z-Wave test device: transmits, receives and measures what a script says.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bs_oswrap.h"
#include "bs_tracing.h"
#include "bs_utils.h"
#include "bs_pc_SubG.h"
#include "bs_pc_SubG_utils.h"
#include "bs_pc_SubG_zwave.h"
#include "bs_script_args.h"

/** Longest line of a script. */
#define LINE_SIZE 1024
/** Radix of the packets in the script. */
#define HEX 16
/** Bits in a byte. */
#define BITS 8
/** Time between the power measurements of a CCA, in microseconds. */
#define CCA_PERIOD 10
/** Bit errors tolerated in the sync word. */
#define SYNC_THRESHOLD 1

/** Next microsecond in which something can start. */
static bs_time_t now;
/** Line of the script, for the messages. */
static uint line_nbr;

/** @brief Time for the traces. */
static bs_time_t get_time(void) {
  return now;
}

/** @brief Disconnect when the program ends due to an error. */
static uint8_t clean_up(void) {
  pSubG_dev_terminate_nc();
  return 0;
}

/** @brief The phy disconnected: end. */
static void check(int ret) {
  if (ret == -1) {
    bs_trace_raw(3, "The phy disconnected\n");
    bs_trace_exit("");
  }
}

/** @brief Get the next word of the line, which must be there. */
static char *next_word(void) {
  char *word = strtok(NULL, " \t");

  if (word == NULL) {
    bs_trace_error_line("Line %u of the script is too short\n", line_nbr);
  }
  return word;
}

/** @brief Get a number from the line. */
static double next_number(void) {
  return strtod(next_word(), NULL);
}

/** Names of the data rates. */
static const char *const rate_names[PSUBG_ZW_N_RATES] = {"R1", "R2", "R3", "LR1"};

/** @brief Data rate from a string like "R1", which may go on after a colon. */
static pSubG_zw_rate_t get_rate(const char *s) {
  size_t len = strcspn(s, ":");

  for (uint n = 0; n < PSUBG_ZW_N_RATES; n++) {
    if (strlen(rate_names[n]) == len && strncmp(s, rate_names[n], len) == 0) {
      return n;
    }
  }
  bs_trace_error_line("Line %u of the script has the wrong rate %s\n", line_nbr, s);
  return PSUBG_ZW_N_RATES;
}

/** @brief Transmit. */
static void transmit(const pSubG_tx_t *tx, const uint8_t *packet) {
  pSubG_tx_done_t done;

  check(pSubG_dev_req_tx_nc_b(tx, packet, &done));
  now = done.end_time;
  bs_trace_raw_time(0, "TX done\n");
  now++;
}

/** @brief TX rate freq power bytes: transmit a frame. */
static void do_tx(void) {
  uint8_t psdu[PSUBG_ZW_MAX_PSDU + PSUBG_ZW_MAX_FCS];
  pSubG_zw_rate_t rate = get_rate(next_word());
  pSubG_freq_t freq = next_number();
  double power = next_number();
  const char *hex = next_word();
  uint16_t size = strlen(hex) / 2;
  pSubG_tx_t tx;

  if (size + PSUBG_ZW_MAX_FCS > PSUBG_ZW_MAX_PSDU) {
    bs_trace_error_line("Line %u of the script has too long a frame\n", line_nbr);
  }
  for (uint i = 0; i < size; i++) {
    char byte[] = {hex[2 * i], hex[2 * i + 1], 0};

    psdu[i] = strtoul(byte, NULL, HEX);
  }
  size = pSubG_zw_add_fcs(rate, psdu, size);
  pSubG_zw_fill_tx(&tx, now, rate, freq, power, pSubG_zw_preamble_bytes[rate] * BITS, size);
  transmit(&tx, psdu);
}

/** @brief BEAM rate freq power node hash duration: transmit beam frames back to back. */
static void do_beam(void) {
  pSubG_zw_rate_t rate = get_rate(next_word());
  pSubG_freq_t freq = next_number();
  double power = next_number();
  uint8_t beam[PSUBG_ZW_BEAM_SIZE_LR] = {PSUBG_ZW_BEAM_TAG};
  uint16_t node, size = pSubG_zw_beam_size(rate);
  uint32_t duration;
  pSubG_tx_t tx;

  node = next_number();
  /* That of Long Range has 4 bits of transmit power, here 0, and 12 of node ID */
  beam[size - 3] = node >> BITS;
  beam[0] = PSUBG_ZW_BEAM_TAG;
  beam[size - 2] = node;
  beam[size - 1] = next_number();
  duration = next_number();
  pSubG_zw_fill_tx(&tx, now, rate, freq, power, pSubG_zw_beam_preamble_bytes[rate] * BITS,
                   size);
  tx.packet_period = tx.packet_duration;
  tx.end_time = now + BS_MAX(duration / tx.packet_period, 1) * tx.packet_period;
  transmit(&tx, beam);
}

/** @brief CW freq power duration: transmit something nobody can receive. */
static void do_cw(void) {
  pSubG_tx_t tx = {.start_time = now, .abort = {TIME_NEVER, TIME_NEVER}};

  tx.radio_params.modulation = PSUBG_MOD_CWTONE;
  tx.radio_params.center_freq = next_number();
  tx.power_level = pSubG_power_from_d(next_number());
  tx.end_time = now + (bs_time_t)next_number();
  transmit(&tx, NULL);
}

/** @brief Print a received packet. */
static void print_rx(const pSubG_rx_done_t *done, pSubG_zw_rate_t rate, const uint8_t *packet) {
  char bytes[2 * PSUBG_MAX_PACKET_SIZE + 1] = "";
  int size = done->packet_size;
  const char *what;

  if (done->status != PSUBG_RXSTATUS_OK) {
    what = "ERROR";
  } else if (pSubG_zw_is_beam(rate, packet, size)) {
    what = "BEAM";
  } else {
    size = pSubG_zw_check_fcs(rate, packet, size);
    what = (size >= 0) ? "FRAME" : "BAD FCS";
  }
  for (int i = 0; i < size; i++) {
    sprintf(&bytes[2 * i], "%02x", packet[i]);
  }
  bs_trace_raw_time(0, "RX %s %s ch%u %.1f dBm %s\n", what, rate_names[rate], done->channel,
                    pSubG_RSSI_value_to_dBm(done->rssi), bytes);
}

/** @brief RX duration rate:freq...: receive everything there is, hopping over the channels. */
static void do_rx(void) {
  static uint8_t packet[PSUBG_MAX_PACKET_SIZE];
  bs_time_t end = now + (bs_time_t)next_number();
  pSubG_rx_t rx = {.abort = {TIME_NEVER, TIME_NEVER}, .sync_threshold = SYNC_THRESHOLD};
  pSubG_rx_channel_t channels[PSUBG_RX_MAX_CHANNELS];
  pSubG_zw_rate_t rates[PSUBG_RX_MAX_CHANNELS];
  char *word;

  while (((word = strtok(NULL, " \t")) != NULL) && (rx.n_channels < PSUBG_RX_MAX_CHANNELS)) {
    uint c = rx.n_channels++;

    rates[c] = get_rate(word);
    pSubG_zw_fill_rx_channel(&channels[c], rates[c], strtod(word + strcspn(word, ":") + 1, NULL));
  }
  while (now < end) {
    pSubG_rx_done_t done;

    rx.start_time = now;
    rx.scan_duration = end - now;
    check(pSubG_dev_req_rx_nc_b(&rx, channels, &done, packet, sizeof(packet)));
    now = done.end_time;
    if (done.status == PSUBG_RXSTATUS_NOSYNC) {
      bs_trace_raw_time(0, "RX end\n");
    } else {
      print_rx(&done, rates[done.channel], packet);
    }
    now++;
  }
}

/** @brief CCA rate freq threshold duration: check if a channel is busy. */
static void do_cca(void) {
  pSubG_rx_channel_t ch;
  pSubG_cca_done_t done;
  pSubG_cca_t cca = {.start_time = now, .abort = {TIME_NEVER, TIME_NEVER},
                     .scan_period = CCA_PERIOD};
  pSubG_zw_rate_t rate = get_rate(next_word());

  pSubG_zw_fill_rx_channel(&ch, rate, next_number());
  cca.radio_params = ch.radio_params;
  cca.rssi_threshold = pSubG_RSSI_value_from_dBm(next_number());
  cca.scan_duration = next_number();
  check(pSubG_dev_req_cca_nc_b(&cca, &done));
  now = done.end_time;
  bs_trace_raw_time(0, "CCA %s ave %.1f max %.1f dBm\n", done.rssi_overthreshold ? "busy" : "free",
                    pSubG_RSSI_value_to_dBm(done.RSSI_ave),
                    pSubG_RSSI_value_to_dBm(done.RSSI_max));
  now++;
}

/** The commands. */
static const struct {
  const char *name;
  void (*f)(void);
} commands[] = {
  {"TX", do_tx}, {"BEAM", do_beam}, {"CW", do_cw}, {"RX", do_rx}, {"CCA", do_cca},
};

/** @brief Run one line of the script. */
static void run_line(char *line) {
  char *word;
  pb_wait_t wait;

  line[strcspn(line, "#\r\n")] = 0;
  word = strtok(line, " \t");
  if (word == NULL) {
    return;
  }
  wait.end = strtod(word, NULL);
  if (wait.end > now) {
    /* A request must arrive before its start */
    wait.end -= 1;
    check(pSubG_dev_req_wait_nc_b(&wait));
    now = wait.end + 1;
  }
  word = next_word();
  for (uint i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
    if (strcmp(word, commands[i].name) == 0) {
      commands[i].f();
      return;
    }
  }
  bs_trace_error_line("Line %u of the script has the unknown command %s\n", line_nbr, word);
}

/** @brief Run the device. */
int main(int argc, char *argv[]) {
  script_args_t args;
  char line[LINE_SIZE];
  FILE *script;

  bs_trace_register_time_function(get_time);
  bs_script_argsparse(argc, argv, &args);
  bs_trace_register_cleanup_function(clean_up);
  script = bs_fopen(args.script, "r");
  if (pSubG_dev_initcom_nc(args.device_nbr, args.s_id, args.p_id) != 0) {
    bs_trace_error_line("Could not connect to the phy\n");
  }
  now = 1; /* The first microsecond in which something can start */
  while (fgets(line, sizeof(line), script) != NULL) {
    line_nbr++;
    run_line(line);
  }
  fclose(script);
  pSubG_dev_disconnect_nc();
  return 0;
}
