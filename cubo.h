/*
 * cubo.h - O cubo mágico como o robô o "enxerga" e as coordenadas do Kociemba
 *
 * POR QUE NÚMEROS?
 *   Um humano olha o cubo e reconhece padrões (cruz, pares, últimas camadas).
 *   Um robô não reconhece nada: ele só calcula. Para BUSCAR uma solução, o
 *   cubo precisa virar um número, isto é, um vértice de um grafo.
 *
 * REPRESENTAÇÃO "PEÇA POR PEÇA"
 *   O cubo tem 8 cantos e 12 arestas (os centros nunca saem do lugar).
 *   Cada peça tem uma POSIÇÃO (onde está) e uma ORIENTAÇÃO (como está virada):
 *     cp[i] = qual canto está na posição i      co[i] = torção desse canto (0, 1 ou 2)
 *     ep[i] = qual aresta está na posição i     eo[i] = inversão dessa aresta (0 ou 1)
 *
 * VISÃO DE GRAFO
 *   Cada estado possível do cubo é um VÉRTICE (são 43 quintilhões, 4,3 x 10^19)
 *   e cada giro de face é uma ARESTA que liga um estado a outro (18 por vértice:
 *   6 faces x 3 giros). Resolver = achar um caminho do estado atual até o
 *   estado resolvido. Procurar no grafo inteiro é impossível, então o
 *   Kociemba divide a busca em duas fases:
 *
 *   FASE 1  Sair do estado embaralhado e chegar ao subgrupo G1 usando os 18 giros.
 *           G1 = estados alcançáveis girando só U, D, R2, L2, F2 e B2.
 *           Estar em G1 é o mesmo que ter twist = flip = slice = 0 (veja abaixo).
 *           Espaço de busca: 2187 x 2048 x 495 = cerca de 2,2 bilhões de estados.
 *
 *   FASE 2  Dentro do G1, usar SÓ 10 giros (U, U2, U', D, D2, D', R2, L2, F2, B2).
 *           Eles nunca estragam twist/flip/slice, então só falta ajeitar as
 *           posições: cantos (8! = 40320), arestas de cima e de baixo (8! = 40320)
 *           e arestas do meio (4! = 24). Cerca de 39 bilhões de combinações
 *           (só metade é alcançável, por causa da paridade).
 *
 *   Duas buscas pequenas (2,2 bi + ~20 bi) em vez de uma gigante (43 quintilhões).
 *   É assim que um robô encontra soluções de ~20 movimentos em milissegundos.
 */

 /* =============== CÓDIGO =============== */
#ifndef CUBO_H
#define CUBO_H

#include <stdlib.h>
#include <string.h>

typedef struct {
    int cp[8], co[8];
    int ep[12], eo[12];
} Cubo;

/* Posições dos cantos:  URF UFL ULB UBR DFR DLF DBL DRB          (0..7)
 * Posições das arestas: UR UF UL UB DR DF DL DB FR FL BL BR      (0..11)
 * (U = cima, D = baixo, R = direita, L = esquerda, F = frente, B = trás.
 *  Um canto como URF é o encontro das faces U, R e F.)
 * As arestas 8..11 (FR FL BL BR) formam a camada do meio, a "UD-slice". */

/*
 * GIROS[6] - a "tabela de movimentos" do cubo
 *
 * Girar uma face 90 graus no sentido horário faz DUAS coisas ao mesmo tempo:
 *   1) TROCA peças de lugar          -> permutação   (campos cp e ep)
 *   2) TORCE ou INVERTE algumas peças -> orientação   (campos co e eo)
 * Por isso guardamos cada giro como um "Cubo": o estado em que um cubo
 * resolvido ficaria depois daquele giro. Aplicar um giro a qualquer cubo é
 * compor o estado atual com esse "cubo-giro" (função cubo_girar).
 *
 * Como ler a permutação, com o giro U: cp = {3,0,1,2,4,5,6,7}
 *   "a posição 0 passa a ter o canto que estava na 3; a 1 passa a ter o que
 *    estava na 0; a 2, o que estava na 1; a 3, o que estava na 2".
 *   Os quatro cantos de cima giram em ciclo e os de baixo (4..7) ficam
 *   parados (cp[i] = i). O mesmo vale para as arestas em ep.
 *
 * Como ler a orientação (co e eo): é o valor SOMADO à orientação da peça que
 * chega naquela posição. Cantos somam 0, 1 ou 2 (módulo 3); arestas somam 0 ou
 * 1 (módulo 2).
 *   - U e D nunca mudam orientação: as linhas de co/eo são todas zero.
 *   - R e L torcem cantos, mas não invertem arestas.
 *   - F e B torcem cantos E invertem arestas.
 *   É por isso que R2, L2, F2 e B2 (dois giros) mantêm twist/flip em zero
 *   e fazem parte do G1: duas torções de 1 + 2 = 3 voltam a zero.
 *
 * A ordem (U, R, F, D, L, B) é a mesma da string "URFDLB" em cubo_embaralhar,
 * então o índice da face é também o índice nesta tabela.
 *
 * Só existem 6 linhas porque os outros 12 giros são repetições:
 * meia volta (R2) = girar 2 vezes; anti-horário (R') = girar 3 vezes.
 */
static const Cubo GIROS[6] = {
    /* U */ {{3,0,1,2,4,5,6,7}, {0,0,0,0,0,0,0,0},
             {3,0,1,2,4,5,6,7,8,9,10,11}, {0,0,0,0,0,0,0,0,0,0,0,0}},
    /* R */ {{4,1,2,0,7,5,6,3}, {2,0,0,1,1,0,0,2},
             {8,1,2,3,11,5,6,7,4,9,10,0}, {0,0,0,0,0,0,0,0,0,0,0,0}},
    /* F */ {{1,5,2,3,0,4,6,7}, {1,2,0,0,2,1,0,0},
             {0,9,2,3,4,8,6,7,1,5,10,11}, {0,1,0,0,0,1,0,0,1,1,0,0}},
    /* D */ {{0,1,2,3,5,6,7,4}, {0,0,0,0,0,0,0,0},
             {0,1,2,3,5,6,7,4,8,9,10,11}, {0,0,0,0,0,0,0,0,0,0,0,0}},
    /* L */ {{0,2,6,3,4,1,5,7}, {0,1,2,0,0,2,1,0},
             {0,1,10,3,4,5,9,7,8,2,6,11}, {0,0,0,0,0,0,0,0,0,0,0,0}},
    /* B */ {{0,1,3,7,4,5,2,6}, {0,0,1,2,0,0,2,1},
             {0,1,2,11,4,5,6,10,8,9,3,7}, {0,0,0,1,0,0,0,1,0,0,1,1}}
};

/* Coloca o cubo no estado final (resolvido): cada peça no seu lugar, sem torção */
static void cubo_resolvido(Cubo *c) {
  for (int i = 0; i < 8; i++) { c->cp[i] = i; c->co[i] = 0; }
  for (int i = 0; i < 12; i++) { c->ep[i] = i; c->ep[i] = 0; }
}

/* Aplica um giro horário da face (0..5 = U R F D L B).
 * É a "aresta do grafo": leva o cubo de um estado ao estado vizinho.
 *   nova posição i = peça que estava na posição g->cp[i]
 *   nova orientação = orientação dessa peça + torção do giro */
static void cubo_girar(Cubo *c, int face) {
    const Cubo *g = &GIROS[face];
    Cubo n;
    for (int i = 0; i < 8; i++) {
        n.cp[i] = c->cp[g->cp[i]];
        n.co[i] = (c->co[g->cp[i]] + g->co[i]) % 3;
    }
    for (int i = 0; i < 12; i++) {
        n.ep[i] = c->ep[g->ep[i]];
        n.eo[i] = (c->eo[g->ep[i]] + g->eo[i]) % 2;
    }
    *c = n;
}

/* Gera um embaralhamento aleatório, escreve a notação em texto e aplica no cubo.
 * Em um robô real, esse estado viria da câmera; aqui ele é sorteado. */
static void cubo_embaralhar(Cubo *c, char *texto, int qtd) {
    static const char FACES[] = "URFDLB";
    static const char *SUFIXO[] = {"", "2", "'"}; /* 1, 2 ou 3 quartos de volta */
    int anterior = -1;
    texto[0] = '\0';
    cubo_resolvido(c);
    for (int i = 0; i < qtd; i++) {
        int face;
        do { face = rand() % 6; } while (face == anterior); /* evita "R R" */
        anterior = face;
        int vezes = rand() % 3;
        for (int k = 0; k <= vezes; k++) cubo_girar(c, face);
        char mov[3] = { FACES[face], SUFIXO[vezes][0], '\0' };
        if (i > 0) strcat(texto, " ");
        strcat(texto, mov);
    }
}

/*
 * COORDENADA TWIST (torção dos cantos), valores de 0 a 2186
 *
 * Cada canto tem 3 adesivos, e a orientação diz qual deles aponta para cima
 * ou para baixo: 0 = orientado, 1 = torcido 120 graus, 2 = torcido 240 graus.
 *
 * Lemos as torções dos cantos como dígitos de um número na base 3.
 * Só os 7 primeiros entram: a soma das torções dos 8 cantos é sempre múltipla
 * de 3 (é impossível montar um cubo com um canto torcido sozinho), então o 8º é
 * consequência dos outros.
 *
 * Total: 3^7 = 2187 valores. Twist = 0 significa "todos os cantos orientados".
 */
static int coord_twist(const Cubo *c) {
    int r = 0;
    for (int i = 0; i < 7; i++) r = 3 * r + c->co[i];
    return r;
}

/*
 * COORDENADA FLIP (inversão das arestas), valores de 0 a 2047
 *
 * Cada aresta tem 2 adesivos e pode estar no lugar certo mas "virada ao
 * contrário": 0 = orientada, 1 = invertida (flipped).
 *
 * Lemos as inversões como dígitos de um número binário. Só 11 das 12 arestas
 * entram, porque a quantidade de arestas invertidas é sempre par (a 12ª é
 * consequência).
 *
 * Total: 2^11 = 2048 valores. Flip = 0 significa "nenhuma invertida".
 */
static int coord_flip(const Cubo *c) {
    int r = 0;
    for (int i = 0; i < 11; i++) r = 2 * r + c->eo[i];
    return r;
}

/*
 * COMBINAÇÃO C(n, k): de quantas maneiras dá para ESCOLHER k itens entre n,
 * sem importar a ordem.
 * Exemplo:
 * C(4,2) = 6 (AB, AC, AD, BC, BD, CD).
 *  C(n, k) = n! / (k! * (n-k)!)
 *
 * O cálculo é feito passo a passo: depois do passo i, r vale C(n, i),
 * sempre um número inteiro (r * (n-i+1) / i nunca deixa resto).
 * Evita fatoriais enormas que estourariam o int.
 *
 * Aqui ela serve para numerar "quais posições".
 */
static int combinacao(int n, int k) {
    if (k < 0 || k > n) return 0;
    int r = 1;
    for (int i = 1; i <= k; i++) r = r * (n - i + 1) / i;
    return r;
}

/*
 * COORDENADA SLICE (camada do meio), valores de 0 a 494
 *
 * As 4 arestas da camada do meio (FR, FL, BL, BR) comçam nas posições 8 a 11.
 * Depois de embaralhar, elas podem estar em QUAISQUER 4 das 12 posições de arestas.
 * A coordenada diz ONDE elas estão, ignorando qual é qual e a ordem entre elas.
 *
 * São C(12, 4) = 495 possibilidades, numeradas de 0 a 494.
 * slice = 0 significa "as quatro arestas do meio estão na camada do meio".
 *
 * Como o número é montado (sistema numérico combinatório): percorremos as posições
 * de 11 a 0; sempre que encontramos uma aresta no meio (ep >= 8), somamos
 * C(11 - j, achadas + 1), em que "achadas" é quantas vezes já vimos.
 *
 * Cada conjunto de 4 posições gera uma soma diferente, de 0 a 494.
 */
static int coord_slice(const Cubo *c) {
    int r = 0, achadas = 0;
    for (int j = 11; j >= 0; j--)
        if (c->ep[j] >= 8) {
            r += combinacao(11 - j, achadas + 1);
            achadas++;
        }
    return r;
}

/*
 * PERMUTAÇÃO DOS CANTOS como número de 0 a 40319 (código de Lehmer)
 *
 * O código de Lehmer transforma uma permutação em um número único.
 * Para cada posição, conta-se quantos elementos À DIREITA são menores que ele;
 * essas contagens são "dígitos" em uma base que diminui cada posição (8, 7, 6, ... 1),
 * por isso o resultado vai de 0 a 8! - 1 = 40319
 *
 * Exemplo com 3 elementos, permutação [2, 0, 1]:
 *  o 2 tem 2 menores à direita, o 0 tem 0 e o 1 tem 0 -> contagens 2, 0, 0
 *  número = (2 * 2 + 0) * 1 + 0 = 4 ) (de a 5, porque 3! = 6)
 *
 * A permutação dos cantos é usada na fase 2, na qual as coordenadas da fase 1
 * já valem zero e só falta colocar peças nos lugares.
 */
static int coord_cantos(const Cubo *c) {
    int r = 0;
    for (int i = 0; i < 8; i++) {
        int menores = 0;
        for (int j = i + 1; j < 8; j++)
            if (c->cp[j] < c->cp[i]) menores++;
        r = r * (8 - i) + menores;
    }
    return r;
}

#endif
