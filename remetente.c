#include <errno.h>
#include <fcntl.h>      /* open, O_RDWR, O_SYNC */
#include <stdint.h>     /* uint32_t, uint8_t */
#include <stdio.h>      /* printf, fprintf, perror */
#include <stdlib.h>     /* EXIT_SUCCESS, EXIT_FAILURE */
#include <string.h>     /* strlen */
#include <sys/mman.h>   /* mmap, munmap, MAP_SHARED */
#include <unistd.h>     /* close */

/* Endereco fisico da Shared RAM visto pelo ARM (mesmo hardware de 0x00010000 na PRU0) */
#define ARM_SHARED_RAM_PHYS     0x4A310000u
#define MAP_SIZE                0x1000u

/* Estados da caixa de mensagens em shared_u32[0] */
#define MAILBOX_FREE            0u
#define MAILBOX_CMD_READY       1u
#define MAILBOX_RESP_READY      2u

#define MAX_PAYLOAD_BYTES       496u

int main(int argc, char *argv[]) {
    int fd;
    void *map_base;
    volatile uint32_t *shared_u32;
    volatile char *shared_data;
    const char *msg;
    size_t msg_len;
    char resp_buf[MAX_PAYLOAD_BYTES + 1u];

    /* Verifica se foi passado um comando/mensagem e se cabe no buffer */
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <comando_ou_mensagem>\n", argv[0]);
        fprintf(stderr, "Exemplos: %s ligar | %s desligar | %s teste_piso\n",
                argv[0], argv[0], argv[0]);
        return EXIT_FAILURE;
    }

    msg = argv[1];
    msg_len = strlen(msg);
    if (msg_len > MAX_PAYLOAD_BYTES) {
        fprintf(stderr, "Mensagem muito longa (maximo %u bytes).\n", MAX_PAYLOAD_BYTES);
        return EXIT_FAILURE;
    }

    /* Abre /dev/mem com O_SYNC para evitar cache de escrita atrasada no Linux */
    fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) {
        perror("Erro ao abrir /dev/mem (rode com sudo)");
        return EXIT_FAILURE;
    }

    /* Mapeia a Shared RAM no espaco de enderecamento do processo Linux */
    map_base = mmap(NULL, MAP_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, ARM_SHARED_RAM_PHYS);
    if (map_base == MAP_FAILED) {
        perror("Erro no mmap da Shared RAM");
        close(fd);
        return EXIT_FAILURE;
    }

    /* shared_u32[0] = flag, shared_u32[1] = tamanho, shared_data = mensagem/resposta */
    shared_u32 = (volatile uint32_t *)map_base;
    shared_data = (volatile char *)((uint8_t *)map_base + (2u * sizeof(uint32_t)));

    /* Aguarda o canal ficar livre antes de escrever novo comando */
    while (shared_u32[0] != MAILBOX_FREE) {
    }

    /* Escreve payload e tamanho na Shared RAM */
    for (size_t i = 0; i < msg_len; i++) {
        shared_data[i] = msg[i];
    }
    shared_data[msg_len] = '\0';
    shared_u32[1] = (uint32_t)msg_len;

    /* Ordena escritas e avisa a PRU0 que o comando esta pronto */
    __sync_synchronize();
    shared_u32[0] = MAILBOX_CMD_READY;

    /* Espera a PRU0 concluir o processamento e atualizar a flag para 2 */
    while (shared_u32[0] != MAILBOX_RESP_READY) {
    }

    /* Le a resposta devolvida pela PRU0 */
    __sync_synchronize();
    for (size_t i = 0; i < MAX_PAYLOAD_BYTES; i++) {
        char c = shared_data[i];
        resp_buf[i] = c;
        if (c == '\0') {
            break;
        }
    }
    resp_buf[MAX_PAYLOAD_BYTES] = '\0';

    /* Libera o canal voltando a flag para 0 */
    shared_u32[0] = MAILBOX_FREE;
    __sync_synchronize();

    printf("PRU: %s\n", resp_buf);

    /* Libera mapeamento e descritor de arquivo */
    munmap(map_base, MAP_SIZE);
    close(fd);
    return EXIT_SUCCESS;
}