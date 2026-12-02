/*
 * arvore_b.h - Árvore B de grau mínimo T (definição do livro Cormen/CLRS)
 *
 * Regras:
 *   - cada nó guarda no máximo 2T-1 chaves e tem no máximo 2T filhos;
 *   - todo nó, menos a raiz, guarda no mínimo T-1 chaves;
 *   - as chaves de cada nó ficam ordenadas;
 *   - todas as folhas estão no mesmo nível (árvore sempre balanceada).
 *
 * A chave é o ID. Junto dela guardamos a posição do registro no vetor,
 * como um índice de banco de dados de verdade.
 */
#ifndef ARVORE_B_H
#define ARVORE_B_H

#include <stdio.h>
#include <stdlib.h>

typedef struct No {
    int n;               /* quantidade de chaves em uso */
    int folha;           /* 1 se não tem filhos         */
    int *chaves;         /* até 2T-1 IDs                */
    int *posicoes;       /* posição de cada ID no vetor */
    struct No **filhos;  /* até 2T ponteiros            */
} No;

typedef struct {
    int t;               /* grau mínimo                 */
    No *raiz;
    int altura;          /* número de níveis            */
    int total_nos;
    size_t bytes;        /* memória alocada             */
} ArvoreB;

/* malloc que encerra o programa se faltar memória */
static void *alocar(size_t tam) {
    void *p = malloc(tam);
    if (!p) { fprintf(stderr, "Sem memoria\n"); exit(1); }
    return p;
}

static No *no_criar(ArvoreB *a, int folha) {
    int max = 2 * a->t - 1;
    No *no = alocar(sizeof(No));
    no->n = 0;
    no->folha = folha;
    no->chaves = alocar(max * sizeof(int));
    no->posicoes = alocar(max * sizeof(int));
    no->filhos = folha ? NULL : alocar((max + 1) * sizeof(No *));
    a->total_nos++;
    a->bytes += sizeof(No) + 2 * max * sizeof(int)
              + (folha ? 0 : (max + 1) * sizeof(No *));
    return no;
}

static void arvore_iniciar(ArvoreB *a, int t) {
    a->t = t;
    a->total_nos = 0;
    a->bytes = 0;
    a->altura = 1;
    a->raiz = no_criar(a, 1);
}

/* Divide o filho i (que está cheio) de "pai": a chave do meio sobe */
static void dividir_filho(ArvoreB *a, No *pai, int i) {
    int t = a->t;
    No *cheio = pai->filhos[i];
    No *novo = no_criar(a, cheio->folha);

    /* as T-1 maiores chaves vão para o nó novo */
    novo->n = t - 1;
    for (int j = 0; j < t - 1; j++) {
        novo->chaves[j] = cheio->chaves[j + t];
        novo->posicoes[j] = cheio->posicoes[j + t];
    }
    if (!cheio->folha)
        for (int j = 0; j < t; j++) novo->filhos[j] = cheio->filhos[j + t];
    cheio->n = t - 1;

    /* abre espaço no pai */
    for (int j = pai->n; j > i; j--) pai->filhos[j + 1] = pai->filhos[j];
    for (int j = pai->n - 1; j >= i; j--) {
        pai->chaves[j + 1] = pai->chaves[j];
        pai->posicoes[j + 1] = pai->posicoes[j];
    }
    pai->filhos[i + 1] = novo;
    pai->chaves[i] = cheio->chaves[t - 1];
    pai->posicoes[i] = cheio->posicoes[t - 1];
    pai->n++;
}

/* Insere descendo da raiz e dividindo nós cheios no caminho */
static void arvore_inserir(ArvoreB *a, int chave, int posicao) {
    int max = 2 * a->t - 1;

    if (a->raiz->n == max) {          /* único caso em que a árvore cresce */
        No *nova = no_criar(a, 0);
        nova->filhos[0] = a->raiz;
        a->raiz = nova;
        a->altura++;
        dividir_filho(a, nova, 0);
    }

    No *no = a->raiz;
    while (!no->folha) {
        int i = no->n;
        while (i > 0 && chave < no->chaves[i - 1]) i--;
        if (no->filhos[i]->n == max) {
            dividir_filho(a, no, i);
            if (chave > no->chaves[i]) i++;
        }
        no = no->filhos[i];
    }

    int i = no->n - 1;
    while (i >= 0 && chave < no->chaves[i]) {
        no->chaves[i + 1] = no->chaves[i];
        no->posicoes[i + 1] = no->posicoes[i];
        i--;
    }
    no->chaves[i + 1] = chave;
    no->posicoes[i + 1] = posicao;
    no->n++;
}

/* Busca um ID. Retorna a posição no vetor ou -1.
 * "visitados" (opcional) recebe quantos nós foram percorridos. */
static int arvore_buscar(const ArvoreB *a, int chave, int *visitados) {
    const No *no = a->raiz;
    int nivel = 0;
    while (no) {
        int i = 0;
        nivel++;
        while (i < no->n && chave > no->chaves[i]) i++;  /* varre o nó */
        if (i < no->n && chave == no->chaves[i]) {
            if (visitados) *visitados = nivel;
            return no->posicoes[i];
        }
        no = no->folha ? NULL : no->filhos[i];           /* desce */
    }
    if (visitados) *visitados = nivel;
    return -1;
}

/* Libera todos os nós (percurso em pós-ordem) */
static void no_liberar(No *no) {
    if (!no) return;
    if (!no->folha)
        for (int i = 0; i <= no->n; i++) no_liberar(no->filhos[i]);
    free(no->chaves);
    free(no->posicoes);
    free(no->filhos);
    free(no);
}

#endif
