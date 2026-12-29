/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect, beforeAll } from "vitest";
import love from "../packages/love/src/index.ts";

let d3: any;
let physics: any;

function step(world: any, count: number, dt = 1 / 60): void {
  for (let i = 0; i < count; i++) world.update(dt);
}

describe("Phase 7 (3D Physics): love.d3.physics — Jolt rigid bodies, contacts, queries, joints & lifecycle", () => {
  beforeAll(() => {
    d3 = (love as any).d3 ?? (love as any).openModule("d3");
    physics = d3.physics;
    expect(physics).toBeDefined();
  });

  it("drops a sphere onto a static box floor, rests, and dispatches enter/stay contacts with Collider userData", () => {
    const world = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const floor = world.newBoxCollider(0, -0.5, 0, 20, 1, 20, {
        motionType: "static",
        userData: { kind: "floor" },
      });
      const ball = world.newSphereCollider(0, 5, 0, 0.5, {
        restitution: 0,
        friction: 0.5,
        userData: { kind: "ball" },
      });

      expect(floor.shapeType).toBe("box");
      expect(ball.shapeType).toBe("sphere");
      expect(world.getColliderCount()).toBe(2);
      expect(world.getColliders()).toHaveLength(2);
      expect(ball.getPosition().y).toBeCloseTo(5, 3);

      const enterEvents: any[] = [];
      const stayEvents: any[] = [];
      world.setCallbacks({
        enter: (a: any, b: any, info: any) => enterEvents.push({ a, b, info }),
        stay: (a: any, b: any, info: any) => stayEvents.push({ a, b, info }),
      });

      step(world, 300);

      const pos = ball.getPosition();
      expect(pos.x).toBeCloseTo(0, 2);
      expect(pos.y).toBeGreaterThan(0.35);
      expect(pos.y).toBeLessThan(0.65);
      expect(Math.abs(ball.getLinearVelocity().y)).toBeLessThan(0.1);

      expect(enterEvents.length).toBeGreaterThan(0);
      expect(stayEvents.length).toBeGreaterThan(0);

      const first = enterEvents[0];
      expect(first.a).toBeInstanceOf(physics.Collider);
      expect(first.b).toBeInstanceOf(physics.Collider);

      const pair = new Set([first.a, first.b]);
      expect(pair.has(ball)).toBe(true);
      expect(pair.has(floor)).toBe(true);

      const labels = [first.a.getUserData()?.kind, first.b.getUserData()?.kind].sort();
      expect(labels).toEqual(["ball", "floor"]);

      expect(Math.abs(first.info.normal.y)).toBeGreaterThan(0.8);
      expect(Math.abs(first.info.position.y)).toBeLessThan(0.25);
      expect(first.info.depth).toBeGreaterThanOrEqual(0);

      // getTransform() matches the body pose for direct use with a render pass.
      const transform = ball.getTransform();
      expect(transform.data[12]).toBeCloseTo(pos.x, 4);
      expect(transform.data[13]).toBeCloseTo(pos.y, 4);
      expect(transform.data[14]).toBeCloseTo(pos.z, 4);

      const pose = ball.getPose();
      expect(pose.position.distance(pos)).toBeCloseTo(0, 5);
      expect(pose.orientation.w).toBeCloseTo(1, 2);
    } finally {
      world.destroy();
    }
  });

  it("handles restitution bouncing, impulses, forces, and kinematic body motion", () => {
    // Restitution bounce.
    const bounceWorld = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const floor = bounceWorld.newBoxCollider(0, -0.5, 0, 20, 1, 20, {
        motionType: "static",
        restitution: 0.9,
        friction: 0,
      });
      const ball = bounceWorld.newSphereCollider(0, 3, 0, 0.5, {
        restitution: 0.9,
        friction: 0,
        linearDamping: 0,
        angularDamping: 0,
      });
      expect(ball.getRestitution()).toBeCloseTo(0.9, 3);
      expect(floor.getRestitution()).toBeCloseTo(0.9, 3);

      let hits = 0;
      let hasContacted = false;
      bounceWorld.setCallbacks({
        enter: () => {
          hits++;
          hasContacted = true;
        },
      });

      let minY = Infinity;
      let reboundMaxY = -Infinity;
      for (let i = 0; i < 240; i++) {
        bounceWorld.update(1 / 60);
        const y = ball.getPosition().y;
        if (y < minY) minY = y;
        if (hasContacted && y > reboundMaxY) reboundMaxY = y;
      }

      expect(hits).toBeGreaterThan(0);
      expect(minY).toBeLessThan(0.7);
      expect(reboundMaxY).toBeGreaterThan(1.2);
    } finally {
      bounceWorld.destroy();
    }

    // Impulse, force, and kinematic translation.
    const world = physics.newWorld({ gravity: [0, 0, 0] });
    try {
      const body = world.newSphereCollider(0, 0, 0, 0.5, {
        mass: 1,
        linearDamping: 0,
        angularDamping: 0,
      });
      body.applyImpulse(0, 5, 0);
      step(world, 60);
      expect(body.getLinearVelocity().y).toBeGreaterThan(3.5);
      expect(body.getPosition().y).toBeGreaterThan(3.0);
      expect(body.getPosition().y).toBeLessThan(6.5);

      const forced = world.newSphereCollider(5, 0, 0, 0.5, {
        mass: 1,
        linearDamping: 0,
        angularDamping: 0,
      });
      forced.applyForce(0, 60, 0);
      world.update(1 / 60);
      expect(forced.getLinearVelocity().y).toBeGreaterThan(0.5);

      const kin = world.newBoxCollider(-5, 3, 0, 1, 1, 1, {
        motionType: "kinematic",
      });
      expect(kin.isKinematic()).toBe(true);
      expect(kin.getMotionType()).toBe("kinematic");
      kin.setLinearVelocity(2, 0, 0);
      step(world, 30);
      const kp = kin.getPosition();
      expect(kp.x).toBeGreaterThan(-4.3);
      expect(kp.x).toBeLessThan(-3.7);
      expect(kp.y).toBeCloseTo(3, 2);
    } finally {
      world.destroy();
    }

    // A kinematic body ignores gravity.
    const gravityWorld = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const kin = gravityWorld.newBoxCollider(0, 5, 0, 1, 1, 1, {
        motionType: "kinematic",
      });
      kin.setLinearVelocity(1, 0, 0);
      step(gravityWorld, 60);
      expect(kin.getPosition().y).toBeCloseTo(5, 1);
      expect(kin.getPosition().x).toBeGreaterThan(0.7);
      expect(kin.getPosition().x).toBeLessThan(1.3);
    } finally {
      gravityWorld.destroy();
    }
  });

  it("raycasts and raycasts-all against 3D colliders with exact normals, fraction, and tag filters", () => {
    const world = physics.newWorld({
      gravity: [0, 0, 0],
      tags: ["near", "far", "extra"],
    });
    try {
      const near = world.newBoxCollider(0, 0, 0, 2, 2, 2, {
        motionType: "static",
        tag: "near",
      });
      const far = world.newBoxCollider(0, 0, -4, 2, 2, 2, {
        motionType: "static",
        tag: "far",
      });
      expect(near.getTag()).toBe("near");
      expect(far.getTag()).toBe("far");

      // Straight down -Z into the +Z face of the near box (z = 1).
      const hit = world.raycast(0, 0, 10, 0, 0, -1, 20);
      expect(hit).not.toBeNull();
      expect(hit.collider).toBe(near);
      expect(hit.point.x).toBeCloseTo(0, 3);
      expect(hit.point.y).toBeCloseTo(0, 3);
      expect(hit.point.z).toBeCloseTo(1, 3);
      expect(hit.normal.x).toBeCloseTo(0, 3);
      expect(hit.normal.y).toBeCloseTo(0, 3);
      expect(hit.normal.z).toBeCloseTo(1, 3);
      expect(hit.distance).toBeCloseTo(9, 2);
      expect(hit.fraction).toBeCloseTo(0.45, 2);

      // Out of range.
      expect(world.raycast(0, 0, 10, 0, 0, -1, 8)).toBeNull();

      // Side face normal (-X face at x = -1).
      const side = world.raycast(-10, 0, 0, 1, 0, 0, 20);
      expect(side).not.toBeNull();
      expect(side.collider).toBe(near);
      expect(side.point.x).toBeCloseTo(-1, 3);
      expect(side.normal.x).toBeCloseTo(-1, 3);
      expect(side.normal.y).toBeCloseTo(0, 3);
      expect(side.normal.z).toBeCloseTo(0, 3);
      expect(side.distance).toBeCloseTo(9, 2);

      // All hits: near box front face at distance 9, far box front face at 13.
      const all = world.raycastAll(0, 0, 10, 0, 0, -1, 20);
      expect(all).toHaveLength(2);
      const nearHit = all.find((h: any) => h.collider === near);
      const farHit = all.find((h: any) => h.collider === far);
      expect(nearHit).toBeDefined();
      expect(farHit).toBeDefined();
      expect(nearHit.distance).toBeCloseTo(9, 2);
      expect(farHit.distance).toBeCloseTo(13, 2);
      expect(farHit.point.z).toBeCloseTo(-3, 3);
      expect(farHit.normal.z).toBeCloseTo(1, 3);

      // Tag filtering via bitmask.
      const onlyFar = world.raycast(0, 0, 10, 0, 0, -1, 20, "far");
      expect(onlyFar).not.toBeNull();
      expect(onlyFar.collider).toBe(far);
      expect(onlyFar.distance).toBeCloseTo(13, 2);

      const farAll = world.raycastAll(0, 0, 10, 0, 0, -1, 20, "far");
      expect(farAll).toHaveLength(1);
      expect(farAll[0].collider).toBe(far);

      const bothAll = world.raycastAll(0, 0, 10, 0, 0, -1, 20, ["near", "far"]);
      expect(bothAll).toHaveLength(2);

      expect(world.raycast(0, 0, 10, 0, 0, -1, 20, "extra")).toBeNull();
      expect(world.raycastAll(0, 0, 10, 0, 0, -1, 20, "extra")).toEqual([]);

      // Tag collision matrix.
      expect(world.isCollisionEnabledBetween("near", "far")).toBe(true);
      world.disableCollisionBetween("near", "far");
      expect(world.isCollisionEnabledBetween("near", "far")).toBe(false);
      world.enableCollisionBetween("near", "far");
      expect(world.isCollisionEnabledBetween("near", "far")).toBe(true);
    } finally {
      world.destroy();
    }

    // disableCollisionBetween actually suppresses contact generation.
    const ghostWorld = physics.newWorld({ gravity: [0, 0, 0] });
    try {
      const a = ghostWorld.newSphereCollider(0, 0, 0, 0.5, { tag: "ghostA" });
      const b = ghostWorld.newSphereCollider(0.5, 0, 0, 0.5, { tag: "ghostB" });
      let contacts = 0;
      ghostWorld.onEnter = () => {
        contacts++;
      };
      ghostWorld.disableCollisionBetween("ghostA", "ghostB");
      step(ghostWorld, 10);
      expect(contacts).toBe(0);
      expect(a.getPosition().distance(b.getPosition())).toBeLessThan(0.8);
    } finally {
      ghostWorld.destroy();
    }
  });

  it("sensor volumes fire enter/exit events without blocking a falling body", () => {
    const world = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const sensor = world.newBoxCollider(0, 2, 0, 4, 1, 4, {
        motionType: "static",
        isSensor: true,
        tag: "trigger",
      });
      const ball = world.newSphereCollider(0, 5, 0, 0.25, {
        linearDamping: 0,
      });

      expect(sensor.isSensor()).toBe(true);
      expect(ball.isSensor()).toBe(false);

      const enters: any[] = [];
      let exits = 0;
      world.onEnter = (a: any, b: any, info: any) => enters.push({ a, b, info });
      world.onExit = () => {
        exits++;
      };

      step(world, 180);

      expect(enters.length).toBeGreaterThan(0);
      const pair = new Set([enters[0].a, enters[0].b]);
      expect(pair.has(sensor)).toBe(true);
      expect(pair.has(ball)).toBe(true);
      expect(enters[0].a).toBeInstanceOf(physics.Collider);

      // The ball passed through the sensor and continued falling.
      expect(ball.getPosition().y).toBeLessThan(0);
      expect(ball.getLinearVelocity().y).toBeLessThan(-5);
      expect(exits).toBeGreaterThan(0);
    } finally {
      world.destroy();
    }
  });

  it("performs overlapSphere and overlapBox spatial queries with tag filtering and orientation", () => {
    const world = physics.newWorld({
      gravity: [0, 0, 0],
      tags: ["boxA", "sphereB", "boxC"],
    });
    try {
      const boxA = world.newBoxCollider(0, 0, 0, 1, 1, 1, {
        motionType: "static",
        tag: "boxA",
      });
      const sphereB = world.newSphereCollider(2.2, 0, 0, 0.5, {
        motionType: "static",
        tag: "sphereB",
      });
      const boxC = world.newBoxCollider(0, 0, 3, 1, 1, 1, {
        motionType: "static",
        tag: "boxC",
      });

      const localHits = world.overlapSphere(0, 0, 0, 0.8);
      expect(localHits).toContain(boxA);
      expect(localHits).not.toContain(sphereB);
      expect(localHits).not.toContain(boxC);

      const wideHits = world.overlapSphere(1, 0, 0, 1.5);
      expect(wideHits).toContain(boxA);
      expect(wideHits).toContain(sphereB);
      expect(wideHits).not.toContain(boxC);

      const sphereFiltered = world.overlapSphere(1, 0, 0, 1.5, "sphereB");
      expect(sphereFiltered).toEqual([sphereB]);

      // Unrotated wide box along X: reaches boxA and sphereB, not boxC (z = 3).
      const flat = world.overlapBox(0, 0, 0, 8, 2, 2);
      expect(flat).toContain(boxA);
      expect(flat).toContain(sphereB);
      expect(flat).not.toContain(boxC);

      const flatFiltered = world.overlapBox(0, 0, 0, 8, 2, 2, undefined, "sphereB");
      expect(flatFiltered).toEqual([sphereB]);

      // Rotate the box 90 degrees around Y so its 8-unit X extent lies along Z.
      const q = new d3.Quat().fromAxisAngle(0, 1, 0, Math.PI / 2);
      const rotated = world.overlapBox(0, 0, 0, 8, 2, 2, q);
      expect(rotated).toContain(boxA);
      expect(rotated).toContain(boxC);
      expect(rotated).not.toContain(sphereB);
    } finally {
      world.destroy();
    }
  });

  it("constrains dynamic bodies with distance, ball, hinge, and other joints under gravity", () => {
    const simulateJoint = (kind: "distance" | "ball" | "hinge"): number => {
      const world = physics.newWorld({ gravity: [0, -9.81, 0] });
      try {
        const a = world.newSphereCollider(0, 2, 0, 0.3, {
          mass: 1,
          gravityFactor: 0,
          linearDamping: 0.1,
          angularDamping: 0.1,
        });
        const b = world.newSphereCollider(1, 2, 0, 0.3, {
          mass: 1,
          linearDamping: 0.1,
          angularDamping: 0.1,
        });

        let joint: any;
        if (kind === "distance") {
          joint = world.newDistanceJoint(a, b, undefined, undefined, {
            minDistance: 1,
            maxDistance: 1,
          });
        } else if (kind === "ball") {
          joint = world.newBallJoint(a, b, [0.5, 2, 0]);
        } else {
          joint = world.newHingeJoint(a, b, [0.5, 2, 0], [0, 0, 1]);
        }

        expect(joint).toBeInstanceOf(physics.Joint);
        expect(joint.type).toBe(kind);
        expect(joint.colliderA).toBe(a);
        expect(joint.colliderB).toBe(b);
        expect(joint.isDestroyed()).toBe(false);

        step(world, 180);

        const distance = a.getPosition().distance(b.getPosition());

        joint.destroy();
        expect(joint.isDestroyed()).toBe(true);
        joint.destroy(); // double destroy is safe
        expect(world.getColliderCount()).toBe(2);

        return distance;
      } finally {
        world.destroy();
      }
    };

    const distanceSeparation = simulateJoint("distance");
    expect(distanceSeparation).toBeGreaterThan(0.7);
    expect(distanceSeparation).toBeLessThan(1.4);

    expect(simulateJoint("ball")).toBeLessThan(2.5);
    expect(simulateJoint("hinge")).toBeLessThan(2.5);

    // Reference: without any joint, the falling body separates dramatically.
    const freeWorld = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const a = freeWorld.newSphereCollider(0, 2, 0, 0.3, {
        mass: 1,
        gravityFactor: 0,
      });
      const b = freeWorld.newSphereCollider(1, 2, 0, 0.3, { mass: 1 });
      step(freeWorld, 180);
      expect(a.getPosition().distance(b.getPosition())).toBeGreaterThan(10);
    } finally {
      freeWorld.destroy();
    }

    // Remaining joint factories construct valid Joint handles.
    const otherWorld = physics.newWorld({ gravity: [0, 0, 0] });
    try {
      const a1 = otherWorld.newBoxCollider(0, 0, 0, 1, 1, 1);
      const b1 = otherWorld.newBoxCollider(1, 0, 0, 1, 1, 1);
      const weld = otherWorld.newWeldJoint(a1, b1);

      const a2 = otherWorld.newBoxCollider(5, 0, 0, 1, 1, 1);
      const b2 = otherWorld.newBoxCollider(6, 0, 0, 1, 1, 1);
      const slider = otherWorld.newSliderJoint(a2, b2, [1, 0, 0], {
        minLimit: -1,
        maxLimit: 1,
      });

      const a3 = otherWorld.newBoxCollider(10, 0, 0, 1, 1, 1);
      const b3 = otherWorld.newBoxCollider(11, 0, 0, 1, 1, 1);
      const cone = otherWorld.newConeJoint(a3, b3, [10.5, 0, 0], [0, 1, 0], 0.5);

      expect(weld.type).toBe("weld");
      expect(slider.type).toBe("slider");
      expect(cone.type).toBe("cone");
      expect(weld).toBeInstanceOf(physics.Joint);
      expect(slider).toBeInstanceOf(physics.Joint);
      expect(cone).toBeInstanceOf(physics.Joint);

      weld.destroy();
      slider.destroy();
      cone.destroy();
      expect(weld.isDestroyed()).toBe(true);
      expect(slider.isDestroyed()).toBe(true);
      expect(cone.isDestroyed()).toBe(true);
    } finally {
      otherWorld.destroy();
    }
  });

  it("creates convex and mesh colliders from geometry and enforces destroy lifecycle safety", () => {
    // Convex hulls (from createBoxGeometry + flat 3-float points) on a mesh plane.
    const geomWorld = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const boxGeom = d3.createBoxGeometry();
      const planeGeom = d3.createPlaneGeometry(20, 20);

      const convex = geomWorld.newConvexCollider(0, 3, 0, boxGeom, { mass: 1 });
      expect(convex.shapeType).toBe("convex");

      const cubePoints = [
        -0.5, -0.5, -0.5, 0.5, -0.5, -0.5, 0.5, 0.5, -0.5, -0.5, 0.5, -0.5,
        -0.5, -0.5, 0.5, 0.5, -0.5, 0.5, 0.5, 0.5, 0.5, -0.5, 0.5, 0.5,
      ];
      const convexFlat = geomWorld.newConvexCollider(4, 3, 0, cubePoints, {
        mass: 1,
      });
      expect(convexFlat.shapeType).toBe("convex");

      const meshPlane = geomWorld.newMeshCollider(planeGeom);
      expect(meshPlane.shapeType).toBe("mesh");
      expect(meshPlane.getMotionType()).toBe("static");

      step(geomWorld, 240);

      // Convex box (half-extent 0.5) rests at y ~ 0.5 on the plane at y = 0.
      const cp = convex.getPosition();
      expect(cp.y).toBeGreaterThan(0.3);
      expect(cp.y).toBeLessThan(0.8);
      expect(Math.abs(convex.getLinearVelocity().y)).toBeLessThan(0.2);

      // Flat 3-float cube points (half-extent 0.5) also rest at y ~ 0.5.
      const fp = convexFlat.getPosition();
      expect(fp.y).toBeGreaterThan(0.3);
      expect(fp.y).toBeLessThan(0.8);
    } finally {
      geomWorld.destroy();
    }

    // Mesh collider from flat 3-float vertices + explicit Uint32Array indices.
    const meshWorld = physics.newWorld({ gravity: [0, -9.81, 0] });
    try {
      const vertices = new Float32Array([
        -2, 0, -2,
        2, 0, -2,
        2, 0, 2,
        -2, 0, 2,
      ]);
      const indices = new Uint32Array([0, 2, 1, 0, 3, 2]);
      const mesh = meshWorld.newMeshCollider(vertices, indices, {
        restitution: 0.2,
      });
      expect(mesh.shapeType).toBe("mesh");
      expect(mesh.getMotionType()).toBe("static");

      const ball = meshWorld.newSphereCollider(0, 2, 0, 0.5, { restitution: 0 });
      step(meshWorld, 240);
      const by = ball.getPosition().y;
      expect(by).toBeGreaterThan(0.35);
      expect(by).toBeLessThan(0.65);
      expect(Math.abs(ball.getLinearVelocity().y)).toBeLessThan(0.15);
    } finally {
      meshWorld.destroy();
    }

    // Destroy lifecycle: double destroy is safe, use-after-destroy throws.
    const world = physics.newWorld({ gravity: [0, 0, 0] });
    const box = world.newBoxCollider(0, 0, 0, 1, 1, 1, { tag: "alpha" });
    const other = world.newSphereCollider(2, 0, 0, 0.5, { tag: "beta" });
    const joint = world.newWeldJoint(box, other);

    box.destroy();
    expect(box.isDestroyed()).toBe(true);
    expect(joint.isDestroyed()).toBe(true);
    expect(world.getColliderCount()).toBe(1);
    expect(() => box.getPosition()).toThrow();
    expect(() => box.setPosition(0, 0, 0)).toThrow();
    expect(() => box.setLinearVelocity(1, 0, 0)).toThrow();
    box.destroy(); // double destroy is safe
    joint.destroy(); // joint was auto-destroyed with its collider

    other.destroy();
    expect(other.isDestroyed()).toBe(true);
    other.destroy();
    expect(world.getColliderCount()).toBe(0);

    const last = world.newSphereCollider(0, 0, 0, 0.5);
    world.destroy();
    expect(world.isDestroyed()).toBe(true);
    expect(last.isDestroyed()).toBe(true);
    expect(() => last.getPosition()).toThrow();
    last.destroy(); // safe after world destroy
    world.destroy(); // double world destroy is safe
    expect(() => world.update(1 / 60)).toThrow();
    expect(() => world.newBoxCollider(0, 0, 0)).toThrow();
    expect(() => world.getColliders()).toThrow();
    expect(() => world.raycast(0, 0, 0, 0, 0, -1)).toThrow();
  });

  it("exposes collider accessors, pose helpers, motion type toggles, and tag/userData round-trips", () => {
    const world = physics.newWorld({
      gravity: [0, -9.81, 0],
      allowSleep: true,
      maxBodies: 64,
    });
    try {
      expect(world.getGravity().y).toBeCloseTo(-9.81, 2);
      world.setGravity(new d3.Vec3(0, -5, 1));
      expect(world.getGravity().y).toBeCloseTo(-5, 3);
      expect(world.getGravity().z).toBeCloseTo(1, 3);
      world.setGravity([0, -9.81, 0]);
      expect(world.getGravity().y).toBeCloseTo(-9.81, 2);

      const c = world.newBoxCollider(1, 2, 3, 2, 4, 6, {
        friction: 0.4,
        restitution: 0.2,
        mass: 3,
        gravityFactor: 0.5,
        linearDamping: 0.1,
        angularDamping: 0.2,
        tag: "player",
        userData: { id: 7 },
      });

      expect(c.getPosition().x).toBeCloseTo(1, 3);
      expect(c.getPosition().y).toBeCloseTo(2, 3);
      expect(c.getPosition().z).toBeCloseTo(3, 3);
      expect(c.getFriction()).toBeCloseTo(0.4, 3);
      expect(c.getRestitution()).toBeCloseTo(0.2, 3);
      expect(c.getMass()).toBeCloseTo(3, 2);
      expect(c.getGravityScale()).toBeCloseTo(0.5, 3);
      expect(c.getLinearDamping()).toBeCloseTo(0.1, 3);
      expect(c.getAngularDamping()).toBeCloseTo(0.2, 3);
      expect(c.getTag()).toBe("player");
      expect(c.getUserData()).toEqual({ id: 7 });

      // setPosition overloads.
      c.setPosition(4, 5, 6);
      expect(c.getPosition().x).toBeCloseTo(4, 3);
      c.setPosition(new d3.Vec3(7, 8, 9));
      expect(c.getPosition().y).toBeCloseTo(8, 3);
      c.setPosition([1, 2, 3]);
      expect(c.getPosition().z).toBeCloseTo(3, 3);

      // Orientation quaternion + tuple overloads and getPose/setPose.
      const q = new d3.Quat().fromAxisAngle(0, 1, 0, Math.PI / 2);
      c.setOrientation(q);
      let o = c.getOrientation();
      expect(Math.abs(o.dot(q))).toBeCloseTo(1, 3);
      c.setOrientation(0, 0, 0, 1);
      o = c.getOrientation();
      expect(Math.abs(o.w)).toBeCloseTo(1, 3);

      c.setPose([2, 3, 4], q);
      expect(c.getPosition().x).toBeCloseTo(2, 3);
      expect(c.getPosition().y).toBeCloseTo(3, 3);
      expect(c.getPosition().z).toBeCloseTo(4, 3);
      o = c.getOrientation();
      expect(Math.abs(o.dot(q))).toBeCloseTo(1, 3);

      const pose = c.getPose();
      expect(pose.position.distance(c.getPosition())).toBeCloseTo(0, 5);

      const transform = c.getTransform();
      expect(transform.data[12]).toBeCloseTo(2, 3);
      expect(transform.data[13]).toBeCloseTo(3, 3);
      expect(transform.data[14]).toBeCloseTo(4, 3);

      // Velocity overloads.
      c.setLinearVelocity(1, 2, 3);
      expect(c.getLinearVelocity().y).toBeCloseTo(2, 3);
      c.setLinearVelocity(new d3.Vec3(4, 5, 6));
      expect(c.getLinearVelocity().z).toBeCloseTo(6, 3);
      c.setAngularVelocity(0.5, 1, 1.5);
      expect(c.getAngularVelocity().x).toBeCloseTo(0.5, 3);
      c.setAngularVelocity(new d3.Vec3(1, 2, 3));
      expect(c.getAngularVelocity().z).toBeCloseTo(3, 3);
      c.setLinearVelocity(0, 0, 0);
      c.setAngularVelocity(0, 0, 0);

      // Chainable setters & round-trips.
      expect(c.setFriction(0.7)).toBe(c);
      expect(c.getFriction()).toBeCloseTo(0.7, 3);
      expect(c.setRestitution(0.3).getRestitution()).toBeCloseTo(0.3, 3);
      expect(c.setMass(5).getMass()).toBeCloseTo(5, 2);
      expect(c.setGravityScale(0.25).getGravityScale()).toBeCloseTo(0.25, 3);
      expect(c.setLinearDamping(0.3).getLinearDamping()).toBeCloseTo(0.3, 3);
      expect(c.setAngularDamping(0.4).getAngularDamping()).toBeCloseTo(0.4, 3);

      expect(c.setSensor(true).isSensor()).toBe(true);
      expect(c.setSensor(false).isSensor()).toBe(false);

      expect(c.setKinematic(true).isKinematic()).toBe(true);
      expect(c.getMotionType()).toBe("kinematic");
      c.setKinematic(false);
      expect(c.getMotionType()).toBe("dynamic");

      expect(c.setStatic(true).isStatic()).toBe(true);
      expect(c.getMotionType()).toBe("static");
      c.setStatic(false);
      expect(c.getMotionType()).toBe("dynamic");

      expect(c.setAwake(false).isAwake()).toBe(false);
      expect(c.setAwake(true).isAwake()).toBe(true);

      // Tag auto-registration (up to 16 tags) and userData setter.
      expect(c.setTag("enemy")).toBe(c);
      expect(c.getTag()).toBe("enemy");
      expect(c.setUserData({ id: 9 })).toBe(c);
      expect(c.getUserData()).toEqual({ id: 9 });
    } finally {
      world.destroy();
    }
  });
});
