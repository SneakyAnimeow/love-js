/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect, beforeAll } from "vitest";
import { execFileSync } from "node:child_process";
import love, { socket, utf8 } from "../packages/love/src/index.ts";
import enet from "../packages/love/src/enet.ts";

describe("Phase 4: physics (Box2D), thread (worker_threads), enet, compat (socket + utf8)", () => {
  beforeAll(() => {
    love.openModule("data");
    love.openModule("filesystem");
    love.openModule("physics");
    love.openModule("thread");
  });

  describe("love.physics (Box2D)", () => {
    it("simulates falling body collision, fires begin/preSolve/postSolve callbacks, userData, rayCast, and queryBoundingBox", () => {
      love.physics.setMeter(64);
      expect(love.physics.getMeter()).toBe(64);

      const world = love.physics.newWorld(0, 9.81 * 64, true);
      expect(world.type()).toBe("World");
      const [gx, gy] = world.getGravity();
      expect(gx).toBeCloseTo(0, 4);
      expect(gy).toBeCloseTo(9.81 * 64, 3);

      const groundBody = love.physics.newBody(world, 0, 200, "static");
      const groundShape = love.physics.newRectangleShape(400, 20);
      const groundFixture = love.physics.newFixture(groundBody, groundShape);
      groundBody.setUserData({ kind: "ground" });
      groundFixture.setUserData("ground_fix");

      const ballBody = love.physics.newBody(world, 0, 100, "dynamic");
      const ballShape = love.physics.newCircleShape(15);
      const ballFixture = love.physics.newFixture(ballBody, ballShape, 1);
      ballFixture.setRestitution(0.5);
      ballBody.setUserData({ kind: "ball", id: 7 });
      ballFixture.setUserData("ball_fix");

      expect(ballBody.getUserData()).toEqual({ kind: "ball", id: 7 });
      expect(ballFixture.getUserData()).toBe("ball_fix");
      expect(groundBody.getUserData()).toEqual({ kind: "ground" });

      let began = 0;
      let preSolved = 0;
      let postSolved = 0;
      let maxNormalImpulse = 0;
      let pairSeen: string[] = [];

      const beginCb = (a: any, b: any, coll: any) => {
        began++;
        pairSeen = [a.getUserData(), b.getUserData()].sort();
        expect(coll.type()).toBe("Contact");
      };
      const endCb = () => {};
      const preCb = () => {
        preSolved++;
      };
      const postCb = (_a: any, _b: any, _coll: any, normalImpulse: number) => {
        postSolved++;
        if (typeof normalImpulse === "number" && normalImpulse > maxNormalImpulse) {
          maxNormalImpulse = normalImpulse;
        }
      };

      world.setCallbacks(beginCb, endCb, preCb, postCb);
      const cbs = world.getCallbacks();
      expect(cbs[0]).toBe(beginCb);
      expect(cbs[3]).toBe(postCb);

      // Step world for 1.5 seconds so ball drops onto ground
      for (let i = 0; i < 90; i++) {
        world.update(1 / 60);
      }

      expect(began).toBeGreaterThanOrEqual(1);
      expect(preSolved).toBeGreaterThanOrEqual(1);
      expect(postSolved).toBeGreaterThanOrEqual(1);
      expect(maxNormalImpulse).toBeGreaterThan(0);
      expect(pairSeen).toEqual(["ball_fix", "ground_fix"]);

      // Ball should now be resting near y ≈ 175 (ground top is 190, ball radius is 15)
      const [, ballY] = ballBody.getPosition();
      expect(ballY).toBeGreaterThan(150);
      expect(ballY).toBeLessThan(195);

      // Query bounding box
      const queried: string[] = [];
      world.queryBoundingBox(-50, 140, 50, 220, (fix: any) => {
        queried.push(fix.getUserData());
        return true;
      });
      expect(queried).toContain("ground_fix");
      expect(queried).toContain("ball_fix");

      // Raycast straight down through ball and ground
      const hitList: string[] = [];
      world.rayCast(0, 0, 0, 250, (fix: any, _x: number, _y: number, _nx: number, _ny: number, _frac: number) => {
        hitList.push(fix.getUserData());
        return 1; // continue ray
      });
      expect(hitList).toContain("ball_fix");
      expect(hitList).toContain("ground_fix");

      // Distance query
      const [dist] = love.physics.getDistance(groundFixture, ballFixture);
      expect(dist).toBeGreaterThanOrEqual(0);

      world.destroy();
      expect(world.isDestroyed()).toBe(true);
    });

    it("supports all Shape types and Joint subclasses", () => {
      const world = love.physics.newWorld(0, 0, true);
      const b1 = love.physics.newBody(world, 0, 0, "dynamic");
      const b2 = love.physics.newBody(world, 100, 0, "dynamic");
      const b3 = love.physics.newBody(world, 200, 0, "dynamic");

      const poly = love.physics.newPolygonShape([0, 0, 20, 0, 20, 20, 0, 20]);
      expect(poly.getType()).toBe("polygon");
      expect(poly.validate()).toBe(true);

      const edge = love.physics.newEdgeShape(0, 0, 50, 0);
      expect(edge.getType()).toBe("edge");
      expect(edge.getPoints()).toEqual([0, 0, 50, 0]);

      const chain = love.physics.newChainShape(false, [0, 0, 10, 0, 20, 10]);
      expect(chain.getType()).toBe("chain");
      expect(chain.getVertexCount()).toBe(3);

      love.physics.newFixture(b1, poly, 1);
      love.physics.newFixture(b2, love.physics.newCircleShape(10), 1);
      love.physics.newFixture(b3, love.physics.newCircleShape(10), 1);

      const dj = love.physics.newDistanceJoint(b1, b2, 0, 0, 100, 0);
      expect(dj.getType()).toBe("distance");
      expect(dj.getLength()).toBeCloseTo(100, 2);
      dj.setUserData({ tag: "dist" });
      expect(dj.getUserData()).toEqual({ tag: "dist" });

      const rj = love.physics.newRevoluteJoint(b1, b2, 50, 0);
      expect(rj.getType()).toBe("revolute");

      const pj = love.physics.newPrismaticJoint(b2, b3, 150, 0, 1, 0);
      expect(pj.getType()).toBe("prismatic");

      const gj = love.physics.newGearJoint(rj, pj, 2.0);
      expect(gj.getType()).toBe("gear");
      expect(gj.getRatio()).toBeCloseTo(2.0, 4);

      const wj = love.physics.newWeldJoint(b1, b2, 50, 0);
      expect(wj.getType()).toBe("weld");

      const fj = love.physics.newFrictionJoint(b1, b2, 50, 0);
      expect(fj.getType()).toBe("friction");

      const rope = love.physics.newRopeJoint(b1, b2, 0, 0, 100, 0, 120);
      expect(rope.getType()).toBe("rope");
      expect(rope.getMaxLength()).toBeCloseTo(120, 2);

      const mj = love.physics.newMotorJoint(b1, b2);
      expect(mj.getType()).toBe("motor");

      const whj = love.physics.newWheelJoint(b1, b2, 50, 0, 0, 1);
      expect(whj.getType()).toBe("wheel");

      const puj = love.physics.newPulleyJoint(b1, b2, 0, -50, 100, -50, 0, 0, 100, 0, 1);
      expect(puj.getType()).toBe("pulley");

      const mousej = love.physics.newMouseJoint(b2, 100, 0);
      expect(mousej.getType()).toBe("mouse");
      mousej.setTarget(120, 10);
      expect(mousej.getTarget()).toEqual([120, 10]);

      expect(world.getJointCount()).toBe(11);
      world.update(1 / 60);
      world.destroy();
    });
  });

  describe("love.thread (C++ Channel + Node worker_threads)", () => {
    it("supports Channel push/pop/peek/hasRead/performAtomic on main thread", () => {
      const ch = love.thread.newChannel();
      expect(ch.type()).toBe("Channel");
      expect(ch.getCount()).toBe(0);
      expect(ch.pop()).toBeNull();

      const id = ch.push({ msg: "hello", nums: [1, 2, 3] });
      expect(ch.getCount()).toBe(1);
      expect(ch.hasRead(id)).toBe(false);
      expect(ch.peek()).toEqual({ msg: "hello", nums: [1, 2, 3] });

      const atomicRes = ch.performAtomic((c: any, bonus: number) => {
        const v = c.pop();
        return `${v.msg}:${v.nums.length + bonus}`;
      }, 10);
      expect(atomicRes).toBe("hello:13");
      expect(ch.hasRead(id)).toBe(true);
      expect(ch.getCount()).toBe(0);
    });

    it("runs a real Node worker_thread sharing C++ Channels and native ByteData Objects", () => {
      const resultChan = love.thread.getChannel("phase4_worker_result");
      resultChan.clear();

      const payload = love.data.newByteData("love-js-Thread-Payload");
      const t = love.thread.newThread(`
        const [chanName, inputData, multiplier] = globalThis.__loveThreadArgs;
        const out = love.thread.getChannel(chanName);
        const text = inputData.getString();
        const reply = love.data.newByteData(text + ":" + (multiplier * 7));
        out.push(reply);
      `);

      expect(t.type()).toBe("Thread");
      t.start("phase4_worker_result", payload, 6);
      t.wait();

      expect(t.isRunning()).toBe(false);
      expect(t.getError()).toBeNull();

      const replyData = resultChan.pop();
      expect(replyData).not.toBeNull();
      expect(replyData.type()).toBe("ByteData");
      expect(replyData.getString()).toBe("love-js-Thread-Payload:42");
    });

    it("captures worker thread errors cleanly via thread.getError()", () => {
      const t = love.thread.newThread(`
        throw new Error("boom from worker");
      `);
      t.start();
      t.wait();
      expect(t.isRunning()).toBe(false);
      expect(t.getError()).toContain("boom from worker");
    });
  });

  describe("enet (native libenet)", () => {
    it("performs full UDP loopback connect, string + binary send/receive, broadcast, disconnect, and destroy safety", () => {
      expect(enet.linked_version()).toMatch(/^\d+\.\d+\.\d+$/);

      const server = enet.host_create("127.0.0.1:0", 8, 2);
      const serverAddr = server.get_socket_address();
      expect(serverAddr).toMatch(/^127\.0\.0\.1:\d+$/);

      const client = enet.host_create(null, 2, 2);
      const peer = client.connect(serverAddr, 2, 99);
      expect(peer.index()).toBe(1);

      const pumpUntil = (
        pred: (se: any, ce: any) => boolean,
        maxIters = 100
      ): { se: any; ce: any } => {
        let lastSe: any = null;
        let lastCe: any = null;
        for (let i = 0; i < maxIters; i++) {
          const se = server.service(5);
          const ce = client.service(5);
          if (se) lastSe = se;
          if (ce) lastCe = ce;
          if (pred(se, ce)) return { se, ce };
        }
        return { se: lastSe, ce: lastCe };
      };

      // Handshake
      let serverConnected = false;
      let clientConnected = false;
      let connectData = 0;
      pumpUntil((se, ce) => {
        if (se?.type === "connect") {
          serverConnected = true;
          connectData = se.data;
        }
        if (ce?.type === "connect") clientConnected = true;
        return serverConnected && clientConnected;
      });
      expect(serverConnected).toBe(true);
      expect(clientConnected).toBe(true);
      expect(connectData).toBe(99);
      expect(peer.state()).toBe("connected");

      // Send string + binary packet
      peer.send("hello enet", 0, "reliable");
      const { se: rx1 } = pumpUntil((se) => se?.type === "receive");
      expect(rx1?.data).toBe("hello enet");

      peer.send(new Uint8Array([10, 20, 30, 250]), 1, "reliable");
      const { se: rx2 } = pumpUntil((se) => se?.type === "receive");
      expect(rx2?.channel).toBe(1);
      expect([...rx2.dataBuffer]).toEqual([10, 20, 30, 250]);

      // Server broadcast -> client
      server.broadcast("from server", 0, "reliable");
      const { ce: rx3 } = pumpUntil((_se, ce) => ce?.type === "receive");
      expect(rx3?.data).toBe("from server");

      // Clean disconnect & destroyed-host guard
      peer.disconnect(7);
      pumpUntil((se, ce) => se?.type === "disconnect" || ce?.type === "disconnect");

      server.destroy();
      client.destroy();
      expect(() => server.flush()).toThrow();
      expect(() => peer.ping()).toThrow();
    });
  });

  describe("compat/utf8 & compat/socket", () => {
    it("implements Lua 5.3 utf8 semantics (1-based byte offsets, multi-byte codepoints)", () => {
      const s = "Aé🚀"; // 1 + 2 + 4 = 7 UTF-8 bytes, 3 codepoints
      expect(utf8.len(s)).toBe(3);
      expect(utf8.char(65, 0xe9, 0x1f680)).toBe(s);
      expect(utf8.codepoint(s, 1, -1)).toEqual([65, 0xe9, 0x1f680]);
      expect(utf8.offset(s, 2)).toBe(2); // 'é' starts at byte 2
      expect(utf8.offset(s, 3)).toBe(4); // '🚀' starts at byte 4
      expect([...utf8.codes(s)]).toEqual([
        [1, 65],
        [2, 0xe9],
        [4, 0x1f680],
      ]);
    });

    it("implements LuaSocket gettime, sleep, dns, and loopback udp", async () => {
      const t0 = socket.gettime();
      socket.sleep(0.02);
      const t1 = socket.gettime();
      expect(t1 - t0).toBeGreaterThanOrEqual(0.015);
      expect(typeof socket.dns.gethostname()).toBe("string");

      const srv = socket.udp();
      const cli = socket.udp();
      const [bindOk] = await srv.setsockname("127.0.0.1", 0);
      expect(bindOk).toBe(1);
      const [ip, port] = srv.getsockname();
      expect(ip).toBe("127.0.0.1");

      const [sendOk] = await cli.sendto("ping-udp", "127.0.0.1", port as number);
      expect(sendOk).toBe(1);

      // Give libuv a tick to receive the local datagram
      await new Promise((r) => setTimeout(r, 20));
      const [msg, fromIp] = srv.receivefrom();
      expect(msg).toBe("ping-udp");
      expect(fromIp).toBe("127.0.0.1");

      srv.close();
      cli.close();
    });
  });

  describe("Full 19-module love-js boot integration", () => {
    it("boots with all 18 LÖVE modules enabled simultaneously", () => {
      const out = execFileSync(
        process.execPath,
        [
          "--input-type=module",
          "-e",
          `
          import love from "./packages/love/src/index.ts";
          let loaded = [];
          love.conf = (t) => {
            t.window.width = 200;
            t.window.height = 150;
            t.window.vsync = 0;
          };
          love.load = () => {
            const expected = [
              "data", "filesystem", "timer", "event", "keyboard", "joystick",
              "mouse", "touch", "sound", "system", "audio", "image", "video",
              "font", "window", "graphics", "math", "physics", "thread"
            ];
            loaded = expected.filter((m) => Boolean(love[m]));
            love.event.quit(0);
          };
          const code = await love.bootAndRun([]);
          console.log(JSON.stringify({ code, count: loaded.length, loaded }));
          process.exit(code);
          `,
        ],
        { encoding: "utf8", timeout: 15000 }
      ).trim();

      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed.code).toBe(0);
      expect(parsed.count).toBe(19);
    });
  });
});
