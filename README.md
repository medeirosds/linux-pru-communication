# Linux ↔ PRU Communication (BeagleBone Black)

Course project for **Projeto e Implementação de Sistemas Operacionais**, taught by Prof. Jeandro de Mesquita Bezerra, at **Federal University of Ceará (UFC) — Campus Quixadá**[cite: 3, 12].

## Overview

This repository contains the firmware, user-space tools, benchmarks, paper, and presentation for a bidirectional communication project between Linux and the PRU on a BeagleBone Black[cite: 3, 12, 21, 22, 23].

## Authors

- Francisco Regivan Medeiros dos Santos[cite: 12]
- Daniel Vieira Matias[cite: 12]

## Files

- `pru0.c` — PRU firmware[cite: 23]
- `remetente.c` — Linux command/echo sender[cite: 22]
- `bench.c` — Timing and communication benchmarks[cite: 21]
- `artigo_final.pdf` — Final paper[cite: 12]
- `apresentacao.pdf` — Presentation slides[cite: 3]

## Quick Usage

Build and load `pru0.c` onto the PRU via `remoteproc`, then run `remetente` or `bench` as root (`sudo`) on the board[cite: 8, 12, 17, 21, 22]. See `artigo_final.pdf` and `apresentacao.pdf` for the full details[cite: 3, 12].
