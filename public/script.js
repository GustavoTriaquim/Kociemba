/**
 * script.js - Front-end do CuboDB
 *
 * Fala com a API REST do server.js (documentada em /docs).
 */

// Seis estruturas, seis cores do cubo mágico
const ESTRUTURAS = [
  { chave: "VETOR", nome: "Vetor", cor: "#ffffff" },
  { chave: "STRUCT", nome: "Struct", cor: "#c41e3a" },
  { chave: "T3", nome: "B T=3", cor: "#ff5800" },
  { chave: "T10", nome: "B T=10", cor: "#ffd500" },
  { chave: "T30", nome: "B T=30", cor: "#009e60" },
  { chave: "T100", nome: "B T=100", cor: "#0051ba" },
];
const $ = (id) => document.getElementById(id);

// Desenha o logo
for (let i = 0; i < 9; i++) {
  const quadrado = document.createElement("i");
  quadrado.style.background = ESTRUTURAS[(i * 5 + 1) % 6].cor;
  quadrado.style.animationDelay = `${i * 0.3}s`;
  $("logo").appendChild(quadrado);
}

/** Chama a API e transforma erros em exceção (o servidor devolve {erro} com 4xx/5xx) */
async function api(rota, opcoes) {
  const dados = await (await fetch(rota, opcoes)).json();
  if (dados.erro) throw new Error(dados.erro);
  return dados;
}

/** Trava os botões enquanto o C trabalha */
function ocupar(sim) {
  for (const id of ["btnGerar", "btnComparar", "btnBuscar"])
    $(id).disabled = sim;
}

/** Cria o arquivo binário e mostra o dimensionamento de cada árvore */
$("btnGerar").onclick = async () => {
  ocupar(true);
  $("status").textContent = "Gerando 100.000 registros...";
  $("grafico").innerHTML = $("resultado").innerHTML = "";
  try {
    const inicio = performance.now();
    const d = await api("/api/gerar", { method: "POST" }); // muda o estado: POST
    const total = (performance.now() - inicio).toFixed(0);
    const mb = ((d.registros * d.bytesRegistro) / 1048576).toFixed(1);
    $("status").textContent =
      `${d.registros} registros de ${d.bytesRegistro} bytes (${mb} MB) em ${total} ms`;
    $("arvores").innerHTML = d.arvores
      .map(
        (a, i) => `
      <div class="cartao" style="--cor:${ESTRUTURAS[i + 2].cor}">
        <b>T = ${a.t}</b><br>
        Altura: ${a.altura} níveis<br>
        Nós: ${a.nos}<br>
        Máx. chaves por nó: ${a.maxChaves}<br>
        Chaves na raiz: ${a.chavesRaiz}<br>
        Memória: ${a.kb} KB<br>
        Construção: ${a.msConstrucao} ms
      </div>`,
      )
      .join("");
    ocupar(false);
  } catch (e) {
    $("status").textContent = "Erro: " + e.message;
    $("btnGerar").disabled = false;
  }
};

/** Mede cada estrutura com o objeto performance */
$("btnComparar").onclick = async () => {
  ocupar(true);
  $("grafico").innerHTML = ESTRUTURAS.map(
    (e) => `
    <div class="linha" style="--cor:${e.cor}">
      <span>${e.nome}</span>
      <div class="trilho"><div class="barra" id="barra${e.chave}"></div></div>
      <span id="tempo${e.chave}">aguardando...</span>
    </div>`,
  ).join("");

  const tempos = [];
  try {
    for (let i = 0; i < ESTRUTURAS.length; i++) {
      const { chave, nome } = ESTRUTURAS[i];
      $("status").textContent = `Medindo ${nome}...`;
      $("tempo" + chave).textContent = "buscando...";

      const inicio = performance.now();
      const d = await api("/api/bench/" + chave); // o C faz o for de 100000
      const ms = performance.now() - inicio;

      tempos.push({ chave, ms });
      $("tempo" + chave).textContent = `${ms.toFixed(1)} ms (C: ${d.msC} ms)`;
      desenharBarras(tempos);
    }
    $("status").textContent = "Comparação concluída.";
  } catch (e) {
    $("status").textContent = "Erro: " + e.message;
  }
  ocupar(false);
};

/** Largura proporcional ao log do tempo, para as árvores não sumirem */
function desenharBarras(tempos) {
  const maior = Math.max(...tempos.map((t) => Math.log10(t.ms + 1)));
  for (const t of tempos)
    $("barra" + t.chave).style.width =
      `${(100 * Math.log10(t.ms + 1)) / maior}%`;
}

/**
 * Conta a resolução como se fosse o "pensamento" do robô.
 * Coordenadas: calculadas de verdade. Movimentos, tempo e nós: simulados.
 */
function pensamento(r) {
  const fmt = (n) => n.toLocaleString("pt-BR");
  const total = r.mov_fase1 + r.mov_fase2;
  const emG1 = r.twist === 0 && r.flip === 0 && r.slice === 0;
  const passos = [
    [
      "#ffffff",
      "1. Ler o cubo",
      "A câmera lê as 54 cores e o robô monta o estado em peças: 8 cantos e 12 arestas, " +
        "cada uma com posição e orientação. Estado lido, em notação de giros:" +
        `<div>${r.embaralhamento
          .split(" ")
          .map((g) => `<span class="giro">${g}</span>`)
          .join("")}</div>`,
    ],
    [
      "#ff5800",
      "2. Transformar o cubo em números",
      `twist = ${r.twist} (de 0 a 2186), flip = ${r.flip} (de 0 a 2047) e ` +
        `slice = ${r.slice} (de 0 a 494). Juntas, essas três coordenadas dizem em que ` +
        "ponto do grafo de estados o cubo está e quão longe ele fica do G1.",
    ],
    [
      "#ffd500",
      "3. Fase 1: chegar ao grupo G1",
      (emG1
        ? "As três coordenadas já valem 0: o cubo já está no G1 (caso raríssimo). "
        : "As coordenadas ainda não são todas 0, então o cubo está fora do G1. ") +
        `A busca testa giros com os 18 movimentos até zerar as três: ${r.mov_fase1} movimentos.`,
    ],
    [
      "#009e60",
      "4. Fase 2: terminar dentro do G1",
      "Agora só valem 10 giros (U, U2, U', D, D2, D', R2, L2, F2, B2), que não desfazem " +
        `o que a fase 1 conseguiu. A permutação dos cantos é o número ${fmt(r.perm_cantos)} ` +
        `(de 0 a 40319). A busca coloca todas as peças no lugar com ${r.mov_fase2} movimentos.`,
    ],
    [
      "#0051ba",
      "5. Executar com os motores",
      `Total: ${total} movimentos, calculados em ${r.tempo_ms.toFixed(1)} ms por ` +
        `${r.robo} (${r.hardware}) visitando ${fmt(r.nos_busca)} nós. Cada movimento é tempo de ` +
        "motor, por isso o robô prefere pensar mais e mover menos.",
    ],
    [
      "#c41e3a",
      "6. E um humano com F2L?",
      `Resolveria este mesmo cubo com cerca de 50 a 60 movimentos, contra ${total} do robô. ` +
        "O humano ganha em facilidade de reconhecer e executar; o robô ganha em número de movimentos.",
    ],
  ];
  return `<ol class="passos">${passos
    .map(
      ([cor, titulo, texto]) => `
      <li class="passo" style="--cor:${cor}"><b>${titulo}</b><p>${texto}</p></li>`,
    )
    .join("")}</ol>
    <p class="nota">As coordenadas foram calculadas a partir do embaralhamento. Os movimentos
      por fase, o tempo e os nós visitados são simulados nesta versão.</p>`;
}

/** Mostra uma resolução e quanto cada estrutura trabalhou para achá-la */
$("btnBuscar").onclick = async () => {
  try {
    const id = Number($("campoId").value);
    if (!Number.isInteger(id) || id < 1 || id > 100000)
      throw new Error("digite um ID de 1 a 100000");
    const { registro: r, comparacoes, niveis } = await api("/api/buscar/" + id);
    $("resultado").innerHTML = `
      <p style="margin:14px 0 0">Resolução #${r.id}, feita por ${r.robo} (${r.hardware}).</p>
      ${pensamento(r)}
      <p>Para achar este registro: busca sequencial com ${comparacoes} comparações.
        Nós visitados nas árvores B: ${niveis.map((n) => `T=${n.t}: ${n.nos}`).join(" | ")}</p>`;
  } catch (e) {
    $("resultado").innerHTML = `<p>Erro: ${e.message}</p>`;
  }
};
