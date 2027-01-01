// Servidor dos amigos do Qat. Só passa estados e skins: nunca teclas nem texto escrito.
import { DurableObject } from "cloudflare:workers";

const CODIGO = /^[A-Z0-9]{6,12}$/;
const ESTADOS = ["idle", "typing", "fast", "sleep", "choro", "amor", "musica"];
const SKIN = /^[A-Za-z0-9_]{1,40}$/;

async function hash(texto) {
  const h = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(texto));
  return [...new Uint8Array(h)].map((b) => b.toString(16).padStart(2, "0")).join("");
}

export class Sala extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
  }

  async fetch(pedido) {
    const url = new URL(pedido.url);
    const id = url.searchParams.get("id") || "";
    const chave = url.searchParams.get("chave") || "";
    if (!CODIGO.test(id) || chave.length < 20 || chave.length > 100) return new Response("dados inválidos", { status: 400 });

    // A primeira ligação reserva o código; depois só entra quem tiver a mesma chave
    const h = await hash(chave);
    const guardado = await this.ctx.storage.get("k:" + id);
    if (guardado && guardado !== h) return new Response("chave errada", { status: 403 });
    if (!guardado) await this.ctx.storage.put("k:" + id, h);

    for (const velho of this.ctx.getWebSockets(id)) velho.close(4000, "ligado noutro sítio");
    const [cliente, servidor] = Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(servidor, [id]);
    servidor.serializeAttachment({ id, amigos: [], e: "idle", skin: "original", m: 0, h: 0, z: 50 });
    return new Response(null, { status: 101, webSocket: cliente });
  }

  // Só há ligação quando os dois se adicionaram
  amigosDe(eu) {
    const lista = [];
    for (const codigo of eu.amigos)
      for (const ws of this.ctx.getWebSockets(codigo)) {
        const a = ws.deserializeAttachment();
        if (ws.readyState === WebSocket.OPEN && a.amigos.includes(eu.id)) lista.push([ws, a]);
      }
    return lista;
  }

  enviar(ws, dados) {
    try { ws.send(JSON.stringify(dados)); } catch {}
  }

  aviso(a, online = true) {
    return { t: "amigo", codigo: a.id, online, e: a.e, skin: a.skin, m: a.m || 0, h: a.h || 0, z: a.z || 50 };
  }

  webSocketMessage(ws, texto) {
    if (typeof texto !== "string" || texto.length > 1000) return;
    let m;
    try { m = JSON.parse(texto); } catch { return; }
    if (!m) return;
    const eu = ws.deserializeAttachment();

    if (m.t === "amigos" && Array.isArray(m.lista)) {
      const antes = this.amigosDe(eu);
      eu.amigos = [...new Set(m.lista.filter((c) => typeof c === "string" && CODIGO.test(c) && c !== eu.id))].slice(0, 30);
      ws.serializeAttachment(eu);
      for (const [outro, a] of antes) if (!eu.amigos.includes(a.id)) this.enviar(outro, this.aviso(eu, false));
      for (const [outro, a] of this.amigosDe(eu)) {
        this.enviar(outro, this.aviso(eu));
        this.enviar(ws, this.aviso(a));
      }
    } else if (m.t === "estado" && ESTADOS.includes(m.e) && SKIN.test(m.skin || "")) {
      const musica = m.m === 1 ? 1 : 0;
      const humor = [0, 1, 2, 3].includes(m.h) ? m.h : 0;
      const tamanho = [25, 50, 75, 100].includes(m.z) ? m.z : 50;
      if (m.e === eu.e && m.skin === eu.skin && musica === eu.m && humor === eu.h && tamanho === eu.z) return;
      eu.m = musica;
      eu.h = humor;
      eu.z = tamanho;
      eu.e = m.e;
      eu.skin = m.skin;
      ws.serializeAttachment(eu);
      for (const [outro] of this.amigosDe(eu)) this.enviar(outro, this.aviso(eu));
    } else if (m.t === "coracao") {
      for (const [outro, a] of this.amigosDe(eu)) if (a.id === m.para) this.enviar(outro, { t: "coracao", de: eu.id });
    }
  }

  sair(ws) {
    const eu = ws.deserializeAttachment();
    for (const [outro] of this.amigosDe(eu)) this.enviar(outro, this.aviso(eu, false));
  }
  webSocketClose(ws, codigo) {
    if (codigo !== 4000) this.sair(ws);
    try { ws.close(); } catch {}
  }
  webSocketError(ws) { this.sair(ws); }
}

export default {
  fetch(pedido, env) {
    const url = new URL(pedido.url);
    if (url.pathname !== "/ws") return new Response("Qat amigos: servidor a funcionar");
    if (pedido.headers.get("Upgrade") !== "websocket") return new Response("esperava WebSocket", { status: 426 });
    return env.SALA.get(env.SALA.idFromName("qat")).fetch(pedido);
  },
};
