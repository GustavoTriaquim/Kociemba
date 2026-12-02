/*
 * banco.c - Pseudo banco de dados do "diário" de um robô que resolve o cubo
 *           mágico com o algoritmo de Kociemba
 *
 * Cada registro é UMA resolução: o que o robô leu, as coordenadas em que ele
 * transformou o cubo, quantos movimentos usou em cada fase e quanto tempo
 * levou pensando. O robô é o "competidor" deste banco.
 *
 * POR QUE KOCIEMBA EM ROBÔS (e não F2L / método por camadas)?
 *   - Um humano usa F2L/CFOP: reconhece padrões e aplica algoritmos decorados.
 *     Isso é bom para dedos e memória, mas gasta cerca de 50 a 60 movimentos.
 *   - Um robô não sabe reconhecer padrões, porém calcula milhões de estados
 *     por segundo e cada movimento custa tempo de motor. Então compensa
 *     PENSAR muito para MOVER pouco: o Kociemba busca no grafo de estados
 *     (veja cubo.h) e acha soluções de cerca de 20 movimentos.
 *   - Contrapartida: ele precisa de tabelas pré-calculadas em memória.
 *
 * Os campos twist, flip, slice e perm_cantos são CALCULADOS de verdade a
 * partir do embaralhamento. Os campos mov_fase1, mov_fase2, tempo_ms e
 * nos_busca são SIMULADOS (sorteados com rand), pois este trabalho não
 * implementa o solver completo.
 *
 * Compilar:  gcc -O2 -Wall -o banco banco.c
 *
 * O programa fica rodando e conversa com o Node.js por texto:
 * lê um comando por linha (stdin) e responde um JSON por linha (stdout).
 *
 *   GERAR                 cria o arquivo binário e monta todas as estruturas
 *   BENCH <estrutura>     faz 100000 buscas (VETOR, STRUCT, T3, T10, T30, T100)
 *   BUSCAR <id>           retorna um registro e o custo de cada estrutura
 *   NO <t> <caminho>      retorna um nó da árvore B e seus filhos (para o desenho)
 *   CAMINHO <t> <id>      retorna os filhos escolhidos na busca por um ID
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cubo.h"
#include "arvore_b.h"

#define TOTAL   100000
#define BUSCAS  100000
#define ARQUIVO "resolucoes.bin"
#define QTD_ARVORES 4

/* Um registro do banco: 12 campos, tamanho fixo (necessário para ler o
 * arquivo binário com fread e para acessar registros por posição) */
typedef struct {
    int   id;                  /*  1. identificador único (chave da busca)   */
    char  robo[12];            /*  2. nome do robô, ex.: "RB-017"            */
    char  hardware[16];        /*  3. computador do robô (ESP32, Raspberry...)*/
    char  embaralhamento[64];  /*  4. 20 giros aleatórios (estado lido)      */
    int   twist;               /*  5. coordenada de Kociemba (calculada)     */
    int   flip;                /*  6. coordenada de Kociemba (calculada)     */
    int   slice;               /*  7. coordenada de Kociemba (calculada)     */
    int   perm_cantos;         /*  8. permutação dos cantos (calculada)      */
    int   mov_fase1;           /*  9. movimentos da fase 1 (simulado)        */
    int   mov_fase2;           /* 10. movimentos da fase 2 (simulado)        */
    float tempo_ms;            /* 11. tempo de cálculo em ms (simulado)      */
    int   nos_busca;           /* 12. nós visitados pela busca (simulado)    */
} Registro;

static const int GRAUS[QTD_ARVORES] = {3, 10, 30, 100};

static Registro *registros = NULL;  /* vetor de structs                     */
static int      *vetor_ids = NULL;  /* vetor simples, só com os IDs         */
static ArvoreB   arvores[QTD_ARVORES];
static int       carregado = 0;

/* No Windows RAND_MAX vale só 32767, por isso juntamos duas chamadas */
static int sortear(int limite) {
    unsigned int r = ((unsigned int)rand() << 15) ^ (unsigned int)rand();
    return (int)(r % (unsigned int)limite);
}

/* Gera os registros com rand() e grava o arquivo binário (fwrite, modo "wb") */
static int gerar_arquivo(void) {
    static const char *HARDWARES[] = {"ESP32-S3", "Raspberry Pi 4",
        "Arduino Mega", "STM32F4", "Jetson Nano"};

    /* IDs de 1 a TOTAL embaralhados (Fisher-Yates): únicos e fora de ordem */
    int *ids = alocar(TOTAL * sizeof(int));
    for (int i = 0; i < TOTAL; i++) ids[i] = i + 1;
    for (int i = TOTAL - 1; i > 0; i--) {
        int j = sortear(i + 1);
        int tmp = ids[i]; ids[i] = ids[j]; ids[j] = tmp;
    }

    FILE *f = fopen(ARQUIVO, "wb");
    if (!f) { free(ids); return 0; }

    int ok = 1;
    for (int i = 0; i < TOTAL && ok; i++) {
        Registro r;
        Cubo c;
        memset(&r, 0, sizeof r);
        r.id = ids[i];
        snprintf(r.robo, sizeof r.robo, "RB-%03d", 1 + rand() % 40);
        snprintf(r.hardware, sizeof r.hardware, "%s", HARDWARES[rand() % 5]);
        cubo_embaralhar(&c, r.embaralhamento, 20);
        r.twist = coord_twist(&c);
        r.flip = coord_flip(&c);
        r.slice = coord_slice(&c);
        r.perm_cantos = coord_cantos(&c);
        r.mov_fase1 = 6 + rand() % 7;                  /* 6 a 12   (simulado) */
        r.mov_fase2 = 8 + rand() % 9;                  /* 8 a 16   (simulado) */
        r.tempo_ms = 1.0f + (float)sortear(40000) / 100; /* 1 a 401 ms         */
        r.nos_busca = 1000 + sortear(500000);          /* nós visitados       */
        ok = fwrite(&r, sizeof r, 1, f) == 1;
    }
    if (fclose(f) != 0) ok = 0;
    free(ids);
    return ok;
}

static void liberar(void) {
    if (!carregado) return;
    for (int i = 0; i < QTD_ARVORES; i++) no_liberar(arvores[i].raiz);
    free(registros);
    free(vetor_ids);
    carregado = 0;
}

/* Lê o arquivo binário para a memória */
static int ler_arquivo(void) {
    FILE *f = fopen(ARQUIVO, "rb");
    if (!f) return 0;
    registros = alocar(TOTAL * sizeof(Registro));
    size_t lidos = fread(registros, sizeof(Registro), TOTAL, f);
    fclose(f);
    if (lidos != TOTAL) { free(registros); return 0; }
    return 1;
}

static void cmd_gerar(void) {
    liberar();
    if (!gerar_arquivo() || !ler_arquivo()) {
        printf("{\"erro\":\"falha ao gravar ou ler o arquivo\"}\n");
        return;
    }
    vetor_ids = alocar(TOTAL * sizeof(int));
    for (int i = 0; i < TOTAL; i++) vetor_ids[i] = registros[i].id;

    printf("{\"registros\":%d,\"bytesRegistro\":%d,\"arvores\":[",
           TOTAL, (int)sizeof(Registro));
    for (int k = 0; k < QTD_ARVORES; k++) {
        clock_t ini = clock();
        arvore_iniciar(&arvores[k], GRAUS[k]);
        for (int i = 0; i < TOTAL; i++)
            arvore_inserir(&arvores[k], registros[i].id, i);
        double ms = 1000.0 * (clock() - ini) / CLOCKS_PER_SEC;
        printf("%s{\"t\":%d,\"altura\":%d,\"nos\":%d,\"maxChaves\":%d,"
               "\"chavesRaiz\":%d,\"kb\":%d,\"msConstrucao\":%.1f}",
               k ? "," : "", GRAUS[k], arvores[k].altura, arvores[k].total_nos,
               2 * GRAUS[k] - 1, arvores[k].raiz->n,
               (int)(arvores[k].bytes / 1024), ms);
    }
    printf("]}\n");
    carregado = 1;
}

/* Busca sequencial no vetor de IDs. "comp" recebe o número de comparações */
static int buscar_vetor(int id, int *comp) {
    for (int i = 0; i < TOTAL; i++)
        if (vetor_ids[i] == id) { if (comp) *comp = i + 1; return i; }
    return -1;
}

/* Busca sequencial no vetor de structs, olhando o campo id */
static int buscar_struct(int id) {
    for (int i = 0; i < TOTAL; i++)
        if (registros[i].id == id) return i;
    return -1;
}

/* Converte o nome da estrutura em número: 0=VETOR 1=STRUCT 2..5=árvores */
static int codigo_estrutura(const char *nome) {
    static const char *NOMES[] = {"VETOR", "STRUCT", "T3", "T10", "T30", "T100"};
    for (int i = 0; i < 6; i++)
        if (strcmp(nome, NOMES[i]) == 0) return i;
    return -1;
}

/* Faz 100000 buscas na estrutura escolhida */
static void cmd_bench(const char *nome) {
    int e = codigo_estrutura(nome);
    if (e < 0) { printf("{\"erro\":\"estrutura desconhecida\"}\n"); return; }

    /* mesma semente = todas as estruturas procuram os mesmos IDs */
    int *alvos = alocar(BUSCAS * sizeof(int));
    srand(42);
    for (int i = 0; i < BUSCAS; i++) alvos[i] = 1 + sortear(TOTAL);

    int achados = 0;
    clock_t ini = clock();
    for (int i = 0; i < BUSCAS; i++) {
        int pos;
        if (e == 0)      pos = buscar_vetor(alvos[i], NULL);
        else if (e == 1) pos = buscar_struct(alvos[i]);
        else             pos = arvore_buscar(&arvores[e - 2], alvos[i], NULL);
        if (pos >= 0) achados++;  /* usar o resultado impede o -O2 de pular */
    }
    double ms = 1000.0 * (clock() - ini) / CLOCKS_PER_SEC;
    free(alvos);
    printf("{\"estrutura\":\"%s\",\"buscas\":%d,\"achados\":%d,\"msC\":%.1f}\n",
           nome, BUSCAS, achados, ms);
}

static void cmd_buscar(int id) {
    int comp = TOTAL;
    int pos = buscar_vetor(id, &comp);
    if (pos < 0) { printf("{\"erro\":\"ID nao encontrado\"}\n"); return; }
    const Registro *r = &registros[pos];
    printf("{\"registro\":{\"id\":%d,\"robo\":\"%s\",\"hardware\":\"%s\","
           "\"embaralhamento\":\"%s\",\"twist\":%d,\"flip\":%d,\"slice\":%d,"
           "\"perm_cantos\":%d,\"mov_fase1\":%d,\"mov_fase2\":%d,"
           "\"tempo_ms\":%.2f,\"nos_busca\":%d},",
           r->id, r->robo, r->hardware, r->embaralhamento, r->twist, r->flip,
           r->slice, r->perm_cantos, r->mov_fase1, r->mov_fase2, r->tempo_ms,
           r->nos_busca);
    printf("\"comparacoes\":%d,\"niveis\":[", comp);
    for (int k = 0; k < QTD_ARVORES; k++) {
        int visitados = 0;
        arvore_buscar(&arvores[k], id, &visitados);
        printf("%s{\"t\":%d,\"nos\":%d}", k ? "," : "", GRAUS[k], visitados);
    }
    printf("]}\n");
}

/* Posição do grau T no vetor de árvores, ou -1 */
static int indice_grau(int t) {
    for (int k = 0; k < QTD_ARVORES; k++)
        if (GRAUS[k] == t) return k;
    return -1;
}

/* Escreve as chaves de um nó como um vetor JSON */
static void imprimir_chaves(const No *no) {
    printf("{\"folha\":%d,\"chaves\":[", no->folha);
    for (int i = 0; i < no->n; i++)
        printf("%s%d", i ? "," : "", no->chaves[i]);
    printf("]");
}

/* Devolve um nó e seus filhos diretos.
 * O caminho "r.0.3" significa: raiz, filho 0, depois filho 3. */
static void cmd_no(int t, char *caminho) {
    int k = indice_grau(t);
    if (k < 0) { printf("{\"erro\":\"grau invalido\"}\n"); return; }

    const No *no = arvores[k].raiz;
    strtok(caminho, ".");                       /* descarta o "r" */
    for (char *p = strtok(NULL, "."); p; p = strtok(NULL, ".")) {
        int i = atoi(p);
        if (no->folha || i < 0 || i > no->n) {
            printf("{\"erro\":\"no inexistente\"}\n");
            return;
        }
        no = no->filhos[i];
    }

    imprimir_chaves(no);
    printf(",\"filhos\":[");
    if (!no->folha)
        for (int i = 0; i <= no->n; i++) {
            if (i) printf(",");
            imprimir_chaves(no->filhos[i]);
            printf("}");
        }
    printf("]}\n");
}

/* Devolve quais filhos a busca escolhe, da raiz até achar o ID */
static void cmd_caminho(int t, int id) {
    int k = indice_grau(t);
    if (k < 0) { printf("{\"erro\":\"grau invalido\"}\n"); return; }

    const No *no = arvores[k].raiz;
    int primeiro = 1;
    printf("{\"caminho\":[");
    while (no) {
        int i = 0;
        while (i < no->n && id > no->chaves[i]) i++;
        if (i < no->n && id == no->chaves[i]) {
            printf("],\"achou\":1}\n");
            return;
        }
        if (no->folha) break;
        printf("%s%d", primeiro ? "" : ",", i);
        primeiro = 0;
        no = no->filhos[i];
    }
    printf("],\"achou\":0}\n");
}

int main(void) {
    char linha[128], arg[32];
    int id, t;
    while (fgets(linha, sizeof linha, stdin)) {
        if (strncmp(linha, "GERAR", 5) == 0) {
            srand((unsigned)time(NULL));
            cmd_gerar();
        } else if (!carregado) {
            printf("{\"erro\":\"crie as bases primeiro\"}\n");
        } else if (sscanf(linha, "BENCH %31s", arg) == 1) {
            cmd_bench(arg);
        } else if (sscanf(linha, "BUSCAR %d", &id) == 1) {
            cmd_buscar(id);
        } else if (sscanf(linha, "NO %d %31s", &t, arg) == 2) {
            cmd_no(t, arg);
        } else if (sscanf(linha, "CAMINHO %d %d", &t, &id) == 2) {
            cmd_caminho(t, id);
        } else {
            printf("{\"erro\":\"comando desconhecido\"}\n");
        }
        fflush(stdout);  /* sem isso o Node não recebe a resposta */
    }
    liberar();
    return 0;
}
