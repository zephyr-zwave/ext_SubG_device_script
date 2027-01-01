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
#ifndef BS_SCRIPT_ARGS_H
#define BS_SCRIPT_ARGS_H

#include "bs_types.h"
#include "bs_cmd_line.h"
#include "bs_cmd_line_typical.h"

/** Command line arguments. */
typedef struct {
  BS_BASIC_DEVICE_OPTIONS_FIELDS
  /** Script to run. */
  char *script;
} script_args_t;

/** @brief Fill @p args from the defaults and the command line. */
void bs_script_argsparse(int argc, char *argv[], script_args_t *args);

#endif
