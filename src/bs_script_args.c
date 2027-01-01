/*
 * Copyright 2018 Oticon A/S
 * Copyright (c) 2026-2027 Yago Fontoura do Rosario <yago.rosario@hotmail.com.br>
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/**
 * @file
 * @brief Command line arguments (derived from ext_2G4_device_playback).
 */
#include <stdio.h>
#include <stdlib.h>
#include "bs_script_args.h"
#include "bs_tracing.h"
#include "bs_oswrap.h"

/** Name shown in the help. */
char executable_name[] = "bs_device_SubG_script";

/** @brief Print the end of the help. */
void component_print_post_help(void) {
  fprintf(stdout, "This device transmits, receives and measures what a script says, and prints\n"
          "what it gets. See the README for the format of the script.\n\n");
}

/** Where the arguments go, for the callbacks. */
static script_args_t *args_g;

/** @brief -v was found. */
static void cmd_trace_lvl_found(char *argv, int offset) {
  bs_trace_set_level(args_g->verb);
}

/** @brief -gd was found. */
static void cmd_gdev_nbr_found(char *argv, int offset) {
  bs_trace_set_prefix_dev(args_g->global_device_nbr);
}

void bs_script_argsparse(int argc, char *argv[], script_args_t *args) {
  static char default_phy[] = "SubG";
  bs_args_struct_t args_struct[] = {
    /* The library's macro has no other name for the options of a phy device than "2G4" */
    BS_BASIC_DEVICE_2G4_FAKE_OPTIONS_ARG_STRUCT,
    { false, true, false, "script", "file", 's', (void *)&args->script, NULL,
      "Path to the script to run"},
    ARG_TABLE_ENDMARKER
  };

  args_g = args;
  bs_args_typical_dev_set_defaults((bs_basic_dev_args_t *)args, args_struct);
  args->script = NULL;
  bs_args_parse_cmd_line(argc, argv, args_struct);
  bs_args_typical_dev_post_check((bs_basic_dev_args_t *)args, args_struct, default_phy);
}
