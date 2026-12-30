# Linux ↔ PRU Communication (BeagleBone Black)

Course project for **Projeto e Implementação de Sistemas Operacionais**, taught by Prof. Jeandro de Mesquita Bezerra, at **Federal University of Ceará (UFC) — Campus Quixadá**.

## Overview

This repository contains the firmware, user-space tools, benchmarks, paper, and presentation for a bidirectional communication project between Linux and the PRU on a BeagleBone Black.

## Authors

- Francisco Regivan Medeiros dos Santos
- Daniel Vieira Matias

## Files

- `pru0.c` — PRU firmware
- `remetente.c` — Linux command/echo sender
- `bench.c` — Timing and communication benchmarks
- `artigo_final.pdf` — Final paper
- `apresentacao.pdf` — Presentation slides

## Quick Usage

Build and load `pru0.c` onto the PRU via `remoteproc`, then run `remetente` or `bench` as root (`sudo`) on the board. See `artigo_final.pdf` and `apresentacao.pdf` for the full details.

