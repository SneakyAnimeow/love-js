/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// LuaSocket compatibility shim built on Node.js stdlib (`node:net`, `node:dgram`, `node:dns`).
// Covers the most common LÖVE LuaSocket usages: `socket.gettime()`, `socket.sleep()`,
// `socket.dns`, `socket.udp()`, and `socket.tcp()`.

import * as net from "node:net";
import * as dgram from "node:dgram";
import * as dnsPromises from "node:dns/promises";
import * as os from "node:os";

const sleepSab = new Int32Array(new SharedArrayBuffer(4));

/** Returns current UNIX time in seconds with sub-millisecond precision (matches LuaSocket `socket.gettime()`). */
export function gettime(): number {
  return Date.now() / 1000;
}

/** Synchronous sleep for `seconds` (matches LuaSocket `socket.sleep()`). */
export function sleep(seconds: number): void {
  const ms = Math.max(0, Math.round(seconds * 1000));
  if (ms > 0) {
    Atomics.wait(sleepSab, 0, 0, ms);
  }
}

export const dns = {
  gethostname(): string {
    return os.hostname();
  },
  async toip(address: string): Promise<[string, { name: string; ip: string[] }] | [null, string]> {
    try {
      const res = await dnsPromises.lookup(address, { all: true });
      const ips = res.map((r) => r.address);
      return [ips[0] ?? "", { name: address, ip: ips }];
    } catch (e: any) {
      return [null, e?.message ?? String(e)];
    }
  },
  async tohostname(ip: string): Promise<[string, { name: string; alias: string[] }] | [null, string]> {
    try {
      const hosts = await dnsPromises.reverse(ip);
      return [hosts[0] ?? ip, { name: hosts[0] ?? ip, alias: hosts.slice(1) }];
    } catch (e: any) {
      return [null, e?.message ?? String(e)];
    }
  },
};

export interface CompatUdpSocket {
  settimeout(timeout: number): number;
  setsockname(address: string, port: number): Promise<[number | null, string?]>;
  setpeername(address: string, port: number): [number | null, string?];
  sendto(datagram: string | Uint8Array, ip: string, port: number): Promise<[number | null, string?]>;
  send(datagram: string | Uint8Array): Promise<[number | null, string?]>;
  receivefrom(): [string, string, number] | [null, string];
  receive(): [string] | [null, string];
  getsockname(): [string, number] | [null, string];
  close(): void;
}

export function udp(): CompatUdpSocket {
  const sock = dgram.createSocket("udp4");
  const queue: Array<{ data: Buffer; address: string; port: number }> = [];
  let peerAddress: string | null = null;
  let peerPort: number | null = null;
  let closed = false;

  sock.on("message", (msg, rinfo) => {
    queue.push({ data: msg, address: rinfo.address, port: rinfo.port });
  });

  return {
    settimeout(_timeout: number) {
      return 1;
    },
    setsockname(address: string, port: number) {
      return new Promise((resolve) => {
        const host = address === "*" ? "0.0.0.0" : address;
        sock.once("error", (err) => resolve([null, err.message]));
        sock.bind(port, host, () => resolve([1]));
      });
    },
    setpeername(address: string, port: number) {
      if (address === "*") {
        peerAddress = null;
        peerPort = null;
      } else {
        peerAddress = address;
        peerPort = port;
      }
      return [1];
    },
    sendto(datagram: string | Uint8Array, ip: string, port: number) {
      return new Promise((resolve) => {
        const buf = typeof datagram === "string" ? Buffer.from(datagram) : Buffer.from(datagram);
        sock.send(buf, port, ip, (err) => {
          if (err) resolve([null, err.message]);
          else resolve([1]);
        });
      });
    },
    send(datagram: string | Uint8Array) {
      if (!peerAddress || peerPort === null) {
        return Promise.resolve([null, "unconnected"]);
      }
      return this.sendto(datagram, peerAddress, peerPort);
    },
    receivefrom() {
      if (closed) return [null, "closed"];
      const item = queue.shift();
      if (!item) return [null, "timeout"];
      return [item.data.toString("utf8"), item.address, item.port];
    },
    receive() {
      if (closed) return [null, "closed"];
      const item = queue.shift();
      if (!item) return [null, "timeout"];
      return [item.data.toString("utf8")];
    },
    getsockname() {
      try {
        const addr = sock.address();
        return [addr.address, addr.port];
      } catch (e: any) {
        return [null, e?.message ?? String(e)];
      }
    },
    close() {
      if (!closed) {
        closed = true;
        sock.close();
      }
    },
  };
}

export interface CompatTcpSocket {
  connect(host: string, port: number): Promise<[number | null, string?]>;
  send(data: string | Uint8Array): Promise<[number | null, string?]>;
  receive(pattern?: string | number): [string | null, string?];
  settimeout(timeout: number): number;
  close(): void;
}

export function tcp(): CompatTcpSocket {
  let sock: net.Socket | null = null;
  let rxBuf = Buffer.alloc(0);
  let closed = false;

  return {
    connect(host: string, port: number) {
      return new Promise((resolve) => {
        sock = net.createConnection({ host, port }, () => resolve([1]));
        sock.on("data", (chunk) => {
          rxBuf = Buffer.concat([rxBuf, chunk]);
        });
        sock.on("close", () => {
          closed = true;
        });
        sock.once("error", (err) => resolve([null, err.message]));
      });
    },
    send(data: string | Uint8Array) {
      return new Promise((resolve) => {
        if (!sock || closed) return resolve([null, "closed"]);
        const buf = typeof data === "string" ? Buffer.from(data) : Buffer.from(data);
        sock.write(buf, (err) => {
          if (err) resolve([null, err.message]);
          else resolve([buf.length]);
        });
      });
    },
    receive(pattern: string | number = "*l") {
      if (typeof pattern === "number") {
        if (rxBuf.length >= pattern) {
          const out = rxBuf.subarray(0, pattern).toString("utf8");
          rxBuf = rxBuf.subarray(pattern);
          return [out];
        }
        return [null, closed ? "closed" : "timeout"];
      }
      if (pattern === "*a") {
        if (rxBuf.length > 0) {
          const out = rxBuf.toString("utf8");
          rxBuf = Buffer.alloc(0);
          return [out];
        }
        return [null, closed ? "closed" : "timeout"];
      }
      const nl = rxBuf.indexOf(0x0a);
      if (nl !== -1) {
        const line = rxBuf.subarray(0, nl).toString("utf8").replace(/\r$/, "");
        rxBuf = rxBuf.subarray(nl + 1);
        return [line];
      }
      return [null, closed ? "closed" : "timeout"];
    },
    settimeout(_timeout: number) {
      return 1;
    },
    close() {
      if (sock && !closed) {
        closed = true;
        sock.destroy();
      }
    },
  };
}

export const socket = {
  _VERSION: "LuaSocket 3.0-love-js",
  gettime,
  sleep,
  dns,
  udp,
  tcp,
};

export default socket;
