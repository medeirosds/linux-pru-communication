#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <math.h>

// Ajuste o endereco base e o offset conforme o mapa da sua Shared RAM no PRUSS
// Ex.: PRU-ICSS SRAM/Shared RAM no AM335x fica em torno de 0x4A310000 (alinhar em pagina de 4096 bytes)
#define SHARED_MEM_PHYS_BASE  0x4A310000
#define SHARED_MEM_MAP_SIZE   0x10000      // 64 KB mapeados
#define OFFSET_CMD_FLAG       0x0000       // Flag de sincronizacao / comando (ex: 0 = ocioso, 1 = Linux->PRU, 2 = PRU->Linux)
#define OFFSET_PAYLOAD        0x0010       // Inicio da area de dados compartilhados

#define JITTER_SAMPLES        1000
#define RTT_ITERATIONS        10000
#define MAX_PAYLOAD           496

// Retorna o tempo atual do relogio monotonico do Linux em microssegundos (us)
static inline double get_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}

// Barreira de memoria para garantir que o compilador e a CPU nao reordenem acessos
static inline void mem_barrier(void) {
    __asm__ __volatile__("" ::: "memory");
}

// ============================================================================
// 1. TESTE DE JITTER (1 kHz = 1000.00 us)
// ============================================================================
void medir_jitter_linux(void) {
    double periodos[JITTER_SAMPLES];
    double soma = 0.0, variancia = 0.0;
    double min_p = 1e9, max_p = 0.0;

    printf("=== 1. TESTE DE JITTER (1 kHz / Alvo: 1000.00 us) ===\n");

    // MEDICAO 1A: instante inicial antes de aguardar 1000 us
    double t_anterior = get_time_us();

    for (int i = 0; i < JITTER_SAMPLES; i++) {
        usleep(1000);

        // MEDICAO 1B: instante real em que o Linux retornou a execucao
        double t_atual = get_time_us();
        double dt = t_atual - t_anterior;

        periodos[i] = dt;
        soma += dt;
        if (dt < min_p) min_p = dt;
        if (dt > max_p) max_p = dt;

        t_anterior = t_atual;
    }

    double media = soma / JITTER_SAMPLES;
    for (int i = 0; i < JITTER_SAMPLES; i++) {
        double diff = periodos[i] - media;
        variancia += diff * diff;
    }
    double desvio_padrao = sqrt(variancia / JITTER_SAMPLES);
    double pico_a_pico = max_p - min_p;

    printf("[Linux User-Space]\n");
    printf("  Periodo Medio : %.2f us\n", media);
    printf("  Desvio Padrao : %.2f us (Jitter)\n", desvio_padrao);
    printf("  Pico-a-Pico   : %.2f us (Min: %.2f us | Max: %.2f us)\n\n", pico_a_pico, min_p, max_p);
}

// ============================================================================
// 2. TESTE DE RTT E THROUGHPUT VIA SHARED RAM
// ============================================================================
void medir_shared_ram_rtt(volatile uint8_t *shared_base) {
    volatile uint32_t *flag = (volatile uint32_t *)(shared_base + OFFSET_CMD_FLAG);
    volatile uint8_t *payload_area = shared_base + OFFSET_PAYLOAD;

    uint8_t tx_buf[MAX_PAYLOAD];
    uint8_t rx_buf[MAX_PAYLOAD];
    int tamanhos[] = {16, 64, 128, 256, 496};
    int num_tamanhos = sizeof(tamanhos) / sizeof(tamanhos[0]);

    memset(tx_buf, 0x5A, MAX_PAYLOAD);
    *flag = 0;
    mem_barrier();

    printf("=== 2. TESTE DE RTT E THROUGHPUT VIA SHARED RAM (%d msgs) ===\n", RTT_ITERATIONS);
    printf("%-10s | %-15s | %-18s\n", "Payload", "RTT Medio (us)", "Throughput (KB/s)");
    printf("----------------------------------------------------\n");

    for (int t = 0; t < num_tamanhos; t++) {
        int size = tamanhos[t];
        double soma_rtt = 0.0;

        // Aquecimento inicial para estabilizar caches e leitura da memoria
        for (int w = 0; w < 10; w++) {
            memcpy((void *)payload_area, tx_buf, size);
            mem_barrier();
            *flag = 1; // Avisa a PRU que ha dados prontos na Shared RAM
            while (*flag != 2) {
                // Aguarda a PRU processar e sinalizar resposta (flag == 2)
            }
            memcpy(rx_buf, (const void *)payload_area, size);
            *flag = 0;
            mem_barrier();
        }

        for (int i = 0; i < RTT_ITERATIONS; i++) {
            // MEDICAO 2A: antes de escrever o payload e disparar a flag para a PRU
            double t_inicio = get_time_us();

            // 1. Escreve os dados diretamente na Shared RAM
            memcpy((void *)payload_area, tx_buf, size);
            mem_barrier();

            // 2. Sinaliza para a PRU que a mensagem esta pronta (flag = 1)
            *flag = 1;

            // 3. Espera ativa/polling ate a PRU ler, responder e setar flag = 2
            while (*flag != 2) {
            }

            // 4. Copia a resposta devolvida pela PRU da Shared RAM
            memcpy(rx_buf, (const void *)payload_area, size);

            // MEDICAO 2B: logo apos receber o retorno da PRU
            double t_fim = get_time_us();

            // Libera a flag para a proxima iteracao
            *flag = 0;
            mem_barrier();

            soma_rtt += (t_fim - t_inicio);
        }

        double rtt_medio = soma_rtt / RTT_ITERATIONS;
        // Ida e volta = 2 * size bytes
        double throughput_kbps = ((double)(size * 2) * 1e6) / (rtt_medio * 1024.0);

        printf("%4d B     | %10.2f us   | %12.2f KB/s\n", size, rtt_medio, throughput_kbps);
    }
}

int main(void) {
    // Abre /dev/mem para mapear a regiao fisica da Shared RAM no espaco do processo
    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem_fd < 0) {
        perror("Falha ao abrir /dev/mem (execute como root ou ajuste permissoes)");
        return EXIT_FAILURE;
    }

    // Mapeia o endereco fisico da Shared RAM para um ponteiro virtual no Linux
    void *mapped = mmap(NULL, SHARED_MEM_MAP_SIZE, PROT_READ | PROT_WRITE,
                        MAP_SHARED, mem_fd, SHARED_MEM_PHYS_BASE);
    if (mapped == MAP_FAILED) {
        perror("Falha no mmap da Shared RAM");
        close(mem_fd);
        return EXIT_FAILURE;
    }

    medir_jitter_linux();
    medir_shared_ram_rtt((volatile uint8_t *)mapped);

    munmap(mapped, SHARED_MEM_MAP_SIZE);
    close(mem_fd);
    return EXIT_SUCCESS;
}