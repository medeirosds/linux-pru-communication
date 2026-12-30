#include <stdint.h>              /* Tipos inteiros de tamanho fixo (uint32_t, uint8_t) */
#include <string.h>              /* Funcoes de manipulacao de strings (strcmp, strlen) */
#include <pru_cfg.h>             /* Registradores de configuracao do subsistema PRU (CT_CFG) */
#include "resource_table_empty.h"/* Resource table minima exigida pelo remoteproc */

/* Endereco base da Shared RAM (12 KB) no espaco de enderecamento da PRU0 */
#define PRU_SHARED_RAM_ADDR     0x00010000u

/* Enderecos do GPIO1 (LEDs USR0..USR3 ficam nos bits 21..24) */
#define GPIO1_BASE_ADDR         0x4804C000u
#define GPIO1_CLEARDATAOUT_OFF  0x190u  /* Registrador para limpar (apagar) bits em 1 */
#define GPIO1_SETDATAOUT_OFF    0x194u  /* Registrador para setar (acender) bits em 1 */
#define USR_LEDS_MASK           ((1u << 21) | (1u << 22) | (1u << 23) | (1u << 24))

/* Estados da caixa de mensagens em shared_u32[0] */
#define MAILBOX_FREE            0u      /* Canal livre */
#define MAILBOX_CMD_READY       1u      /* Comando escrito pelo Linux */
#define MAILBOX_RESP_READY      2u      /* Resposta pronta pela PRU0 */

#define MAX_PAYLOAD_BYTES       496u

/* Ponteiros volatile para a Shared RAM e registradores do GPIO1, evitando cache/otimizacao indevida */
volatile uint32_t * const shared_u32 = (volatile uint32_t *)PRU_SHARED_RAM_ADDR;
volatile char * const shared_data    = (volatile char *)(PRU_SHARED_RAM_ADDR + (2u * sizeof(uint32_t)));
volatile uint32_t * const gpio1_clr  = (volatile uint32_t *)(GPIO1_BASE_ADDR + GPIO1_CLEARDATAOUT_OFF);
volatile uint32_t * const gpio1_set  = (volatile uint32_t *)(GPIO1_BASE_ADDR + GPIO1_SETDATAOUT_OFF);

/* Copia string da memoria compartilhada volatile para um buffer local da PRU0 */
static void copy_from_volatile(char *dst, volatile const char *src, uint32_t max_len) {
    uint32_t i = 0;
    while (i < max_len) {
        char c = src[i];
        dst[i] = c;
        if (c == '\0') {
            break;
        }
        i++;
    }
    dst[max_len] = '\0';
}

/* Copia string local para a memoria compartilhada volatile */
static void copy_to_volatile(volatile char *dst, const char *src) {
    uint32_t i = 0;
    while (src[i] != '\0' && i < MAX_PAYLOAD_BYTES) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

/* Garante que as escritas de dados ocorram antes da atualizacao da flag de estado */
static inline void pru_mem_barrier(void) {
    __asm__ __volatile__(" dmb 0\n" : : : "memory");
}

int main(void) {
    char cmd_buf[MAX_PAYLOAD_BYTES + 1u];
    uint32_t len;

    /* Habilita a porta OCP Master para a PRU0 acessar perifericos externos como o GPIO1 */
    CT_CFG.SYSCFG_bit.STANDBY_INIT = 0;

    /* Loop continuo de 5 ns por ciclo (200 MHz) sem sistema operacional */
    while (1) {
        if (shared_u32[0] == MAILBOX_CMD_READY) {
            len = shared_u32[1];
            if (len > MAX_PAYLOAD_BYTES) {
                len = MAX_PAYLOAD_BYTES;
            }

            copy_from_volatile(cmd_buf, shared_data, len);

            if (strcmp(cmd_buf, "ligar") == 0) {
                *gpio1_set = USR_LEDS_MASK;                 /* Acende USR0..USR3 */
                copy_to_volatile(shared_data, "LEDs Acesos");
                shared_u32[1] = (uint32_t)strlen("LEDs Acesos");
            } else if (strcmp(cmd_buf, "desligar") == 0) {
                *gpio1_clr = USR_LEDS_MASK;                 /* Apaga USR0..USR3 */
                copy_to_volatile(shared_data, "LEDs Apagados");
                shared_u32[1] = (uint32_t)strlen("LEDs Apagados");
            } else {
                copy_to_volatile(shared_data, cmd_buf);     /* Eco da mensagem recebida */
                shared_u32[1] = (uint32_t)strlen(cmd_buf);
            }

            pru_mem_barrier();
            shared_u32[0] = MAILBOX_RESP_READY;             /* Sinaliza resposta pronta */
        }
    }
}