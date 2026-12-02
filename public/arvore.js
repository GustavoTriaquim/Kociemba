/**
 * arvore.js - Desenha a árvore B no navegador
 *
 * A árvore tem 100.000 chaves, grande demais para desenhar inteira.
 * Por isso carregamos sob demanda: mostramos a raiz e seus filhos, e cada
 * clique em um nó abre o próximo nível daquele ramo.
 */
(() => {
  const el = (id) => document.getElementById(id);

  let grau = 3; // T da árvore exibida
  let aberto = []; // índices dos filhos abertos, ex.: [0, 3]
  let procurado = 0; // ID destacado (0 = nenhum)

  /** Pede um dado ao servidor e transforma erro em exceção */
  async function pedir(url) {
    const dados = await (await fetch(url)).json();
    if (dados.erro) throw new Error(dados.erro);
    return dados;
  }

  /** Cria a caixa de um nó. Nós grandes aparecem resumidos. */
  function criarNo(no, noCaminho) {
    const caixa = document.createElement("button");
    caixa.className =
      "no" + (no.folha ? " folha" : "") + (noCaminho ? " caminho" : "");
    caixa.title = `${no.chaves.length} chaves: ${no.chaves.join(", ")}`;

    const total = no.chaves.length;
    let visiveis = [...no.chaves.keys()]; // posições que serão mostradas
    if (total > 5) {
      const achado = no.chaves.indexOf(procurado);
      visiveis = [...new Set([0, 1, achado, total - 1])]
        .filter((i) => i >= 0)
        .sort((a, b) => a - b);
    }

    let anterior = -1;
    for (const i of visiveis) {
      if (i > anterior + 1) adicionar(caixa, `+${i - anterior - 1}`);
      adicionar(caixa, no.chaves[i], no.chaves[i] === procurado);
      anterior = i;
    }
    return caixa;
  }

  function adicionar(caixa, texto, achado = false) {
    const celula = document.createElement("span");
    celula.textContent = texto;
    if (achado) celula.className = "achado";
    caixa.appendChild(celula);
  }

  /** Redesenha a árvore, seguindo o ramo que está aberto */
  async function desenhar() {
    const raiz = await pedir(`/api/no/${grau}/r`);
    const lista = document.createElement("ul");
    let item = document.createElement("li");
    item.appendChild(criarNo(raiz, true));
    lista.appendChild(item);

    let atual = raiz;
    for (let nivel = 0; atual.filhos.length > 0; nivel++) {
      const escolhido = aberto[nivel];
      const filhos = document.createElement("ul");
      let proximoItem = null;

      // com muitos filhos, mostra só o primeiro, o último e os vizinhos do aberto
      const total = atual.filhos.length;
      const foco = escolhido ?? 1;
      const mostrar = (i) =>
        total <= 6 || i === 0 || i === total - 1 || Math.abs(i - foco) <= 1;
      let ultimo = -1;

      atual.filhos.forEach((filho, i) => {
        if (!mostrar(i)) return;
        if (i > ultimo + 1) {
          const salto = document.createElement("li");
          salto.className = "salto";
          salto.textContent = `… ${i - ultimo - 1} nó(s)`;
          filhos.appendChild(salto);
        }
        ultimo = i;
        const li = document.createElement("li");
        const caixa = criarNo(filho, i === escolhido);
        if (!filho.folha) {
          caixa.onclick = () => {
            // clicar no nó já aberto fecha o ramo
            aberto = aberto.slice(0, nivel);
            if (i !== escolhido) aberto.push(i);
            atualizar();
          };
        }
        li.appendChild(caixa);
        filhos.appendChild(li);
        if (i === escolhido) proximoItem = li;
      });
      item.appendChild(filhos);

      if (!proximoItem || atual.filhos[escolhido].folha) break;
      item = proximoItem;
      atual = await pedir(
        `/api/no/${grau}/r.${aberto.slice(0, nivel + 1).join(".")}`,
      );
    }

    el("arvDesenho").replaceChildren(lista);

    // centraliza a rolagem no nó mais profundo do caminho
    const marcados = el("arvDesenho").querySelectorAll(".caminho");
    marcados[marcados.length - 1].scrollIntoView({
      block: "nearest",
      inline: "center",
    });
  }

  async function atualizar(mensagem) {
    try {
      await desenhar();
      el("arvInfo").textContent =
        mensagem ||
        'Clique em um nó azul para abrir os filhos. "+N" indica chaves ocultas ' +
          "(passe o mouse para ver todas). Nós verdes são folhas.";
    } catch (e) {
      el("arvInfo").textContent = "Erro: " + e.message;
      el("arvDesenho").replaceChildren();
    }
  }

  el("arvMostrar").onclick = () => {
    grau = Number(el("arvT").value);
    aberto = [];
    procurado = 0;
    atualizar();
  };

  el("arvBuscar").onclick = async () => {
    const id = Number(el("arvId").value);
    if (!Number.isInteger(id) || id < 1 || id > 100000) {
      el("arvInfo").textContent = "Digite um ID de 1 a 100000.";
      return;
    }
    try {
      grau = Number(el("arvT").value);
      const r = await pedir(`/api/caminho/${grau}/${id}`);
      aberto = r.caminho;
      procurado = id;
      atualizar(
        `ID ${id} encontrado após visitar ${r.caminho.length + 1} nó(s) com T=${grau}.`,
      );
    } catch (e) {
      el("arvInfo").textContent = "Erro: " + e.message;
    }
  };
})();
