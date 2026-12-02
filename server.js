/**
 * server.js - API REST entre o navegador e o programa em C
 *
 * Navegador --HTTP--> Node.js --stdin/stdout--> banco (C)
 *
 * Usa apenas módulos nativos do Node (não precisa de npm install).
 * Executar:  node server.js
 *   Aplicação:  http://localhost:3000
 *   Swagger:    http://localhost:3000/docs   (especificação em /openapi.json)
 */
const http = require("http");
const fs = require("fs");
const path = require("path");
const readline = require("readline");
const { spawn } = require("child_process");

const PORTA = 5050;
const executavel = path.join(
  __dirname,
  process.platform === "win32" ? "banco.exe" : "banco",
);

// Inicia o programa C uma única vez: as árvores ficam vivas na memória dele
const banco = spawn(executavel, [], { cwd: __dirname });
const fila = []; // pedidos esperando resposta, na ordem de envio

banco.on("error", () => {
  console.error("Não encontrei o programa. Compile: gcc -O2 -o banco banco.c");
  process.exit(1);
});
banco.on("exit", (codigo) => {
  console.error("O programa C encerrou, código", codigo);
  process.exit(1);
});

// Cada linha que o C imprime é a resposta do pedido mais antigo da fila
readline.createInterface({ input: banco.stdout }).on("line", (linha) => {
  const pedido = fila.shift();
  if (pedido) pedido(linha);
});

/** Envia um comando ao C e devolve uma Promise com o JSON de resposta */
function comando(texto) {
  return new Promise((resolve) => {
    fila.push(resolve);
    banco.stdin.write(texto + "\n");
  });
}

/** Traduz a URL para um comando. Só aceita valores conhecidos. */
function rota(url) {
  if (url === "/api/gerar") return "GERAR";
  let m = url.match(/^\/api\/bench\/(VETOR|STRUCT|T3|T10|T30|T100)$/);
  if (m) return `BENCH ${m[1]}`;
  m = url.match(/^\/api\/buscar\/(\d{1,6})$/);
  if (m) return `BUSCAR ${m[1]}`;
  m = url.match(/^\/api\/no\/(3|10|30|100)\/(r(\.\d{1,3}){0,10})$/);
  if (m) return `NO ${m[1]} ${m[2]}`;
  m = url.match(/^\/api\/caminho\/(3|10|30|100)\/(\d{1,6})$/);
  if (m) return `CAMINHO ${m[1]} ${m[2]}`;
  return null;
}

/** Escolhe o código HTTP olhando o JSON que o C devolveu */
function statusDe(json) {
  let dados;
  try {
    dados = JSON.parse(json);
  } catch {
    return 500;
  }
  if (!dados.erro) return 200;
  if (/crie as bases/.test(dados.erro)) return 409; // conflito de estado
  if (/nao encontrado|inexistente/.test(dados.erro)) return 404;
  if (/falha/.test(dados.erro)) return 500;
  return 400;
}

/** Responde com JSON */
function responder(res, status, corpo) {
  res.writeHead(status, { "Content-Type": "application/json; charset=utf-8" });
  res.end(typeof corpo === "string" ? corpo : JSON.stringify(corpo));
}

// Arquivos estáticos (pasta public): URL -> [arquivo, tipo]
const ARQUIVOS = {
  "/": ["index.html", "text/html; charset=utf-8"],
  "/index.html": ["index.html", "text/html; charset=utf-8"],
  "/style.css": ["style.css", "text/css; charset=utf-8"],
  "/script.js": ["script.js", "text/javascript; charset=utf-8"],
  "/arvore.js": ["arvore.js", "text/javascript; charset=utf-8"],
  "/docs": ["docs.html", "text/html; charset=utf-8"], // Swagger UI
  "/openapi.json": ["openapi.json", "application/json; charset=utf-8"], // especificação
};

http
  .createServer(async (req, res) => {
    const url = req.url.split("?")[0];

    // 1) Arquivos do front e da documentação
    const arquivo = ARQUIVOS[url];
    if (arquivo && req.method === "GET") {
      const caminho = path.join(__dirname, "public", arquivo[0]);
      return fs.readFile(caminho, (erro, conteudo) => {
        if (erro) {
          console.error("Arquivo não encontrado:", caminho);
          return responder(res, 404, { erro: "arquivo nao encontrado" });
        }
        res.writeHead(200, { "Content-Type": arquivo[1] });
        res.end(conteudo);
      });
    }

    // 2) Rotas da API, que conversam com o programa em C
    const cmd = rota(url);
    if (!cmd) return responder(res, 404, { erro: "rota nao encontrada" });

    // criar as bases muda o estado do servidor, então o correto é POST;
    // o GET continua aceito só por compatibilidade com versões antigas do front
    const permitidos = url === "/api/gerar" ? ["GET", "POST"] : ["GET"];
    if (!permitidos.includes(req.method)) {
      res.setHeader("Allow", permitidos.join(", "));
      return responder(res, 405, { erro: "metodo nao permitido" });
    }

    const resposta = await comando(cmd);
    responder(res, statusDe(resposta), resposta);
  })
  .listen(PORTA, "127.0.0.1", () => {
    console.log(`Abra http://localhost:${PORTA}  (Swagger em /docs)`);
  });
