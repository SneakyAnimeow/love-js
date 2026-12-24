/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect, beforeAll } from "vitest";
import { execFileSync } from "node:child_process";
import love from "../packages/love/src/index.ts";

function createTestWav(
  sampleCount: number,
  sampleRate = 44100,
  channels = 1,
  bitDepth = 16,
  freqHz = 440
): Buffer {
  const bytesPerSample = bitDepth / 8;
  const dataSize = sampleCount * channels * bytesPerSample;
  const buf = Buffer.alloc(44 + dataSize);

  buf.write("RIFF", 0);
  buf.writeUInt32LE(36 + dataSize, 4);
  buf.write("WAVE", 8);
  buf.write("fmt ", 12);
  buf.writeUInt32LE(16, 16);
  buf.writeUInt16LE(1, 20); // PCM
  buf.writeUInt16LE(channels, 22);
  buf.writeUInt32LE(sampleRate, 24);
  buf.writeUInt32LE(sampleRate * channels * bytesPerSample, 28);
  buf.writeUInt16LE(channels * bytesPerSample, 32);
  buf.writeUInt16LE(bitDepth, 34);
  buf.write("data", 36);
  buf.writeUInt32LE(dataSize, 40);

  for (let i = 0; i < sampleCount; i++) {
    const t = i / sampleRate;
    const sample = Math.sin(2 * Math.PI * freqHz * t) * 0.5;
    const intSample = Math.max(-32768, Math.min(32767, Math.round(sample * 32767)));
    for (let ch = 0; ch < channels; ch++) {
      const offset = 44 + (i * channels + ch) * bytesPerSample;
      buf.writeInt16LE(intSample, offset);
    }
  }

  return buf;
}

describe("Phase 3: sound, audio, joystick, touch, video", () => {
  beforeAll(() => {
    love.openModule("filesystem");
    love.openModule("sound");
    love.openModule("audio");
    love.openModule("joystick");
    love.openModule("touch");
    love.openModule("video");
  });

  describe("love.sound", () => {
    it("creates SoundData, supports mono/stereo sample access, clone, and Data buffer inheritance", () => {
      const sd = love.sound.newSoundData(1024, 44100, 16, 2);
      expect(sd.type()).toBe("SoundData");
      expect(sd.typeOf("Data")).toBe(true);
      expect(sd.getSampleCount()).toBe(1024);
      expect(sd.getSampleRate()).toBe(44100);
      expect(sd.getBitDepth()).toBe(16);
      expect(sd.getChannelCount()).toBe(2);
      expect(sd.getDuration()).toBeCloseTo(1024 / 44100, 5);

      // Channel-indexed API (1-based channel)
      sd.setSample(10, 1, 0.5);
      sd.setSample(10, 2, -0.25);
      expect(sd.getSample(10, 1)).toBeCloseTo(0.5, 3);
      expect(sd.getSample(10, 2)).toBeCloseTo(-0.25, 3);

      // Raw interleaved index API
      expect(sd.getSample(20)).toBeCloseTo(0.5, 3);
      expect(sd.getSample(21)).toBeCloseTo(-0.25, 3);

      // Zero-copy Data buffer
      const ab = sd.getBuffer();
      expect(ab.byteLength).toBe(1024 * 2 * 2);

      // Clone independence
      const cloned = sd.clone();
      expect(cloned.getSample(10, 1)).toBeCloseTo(0.5, 3);
      cloned.setSample(10, 1, 0.0);
      expect(sd.getSample(10, 1)).toBeCloseTo(0.5, 3);
    });

    it("decodes in-memory WAV via Decoder and SoundData", () => {
      const wavBuf = createTestWav(4410, 44100, 1, 16, 440);
      const fd = love.filesystem.newFileData(wavBuf, "tone.wav");

      const decoder = love.sound.newDecoder(fd, 4096);
      expect(decoder.type()).toBe("Decoder");
      expect(decoder.getSampleRate()).toBe(44100);
      expect(decoder.getBitDepth()).toBe(16);
      expect(decoder.getChannelCount()).toBe(1);
      expect(decoder.getDuration()).toBeCloseTo(0.1, 3);

      const chunk = decoder.decode();
      expect(chunk).not.toBeNull();
      expect(chunk.getSampleCount()).toBeGreaterThan(0);

      decoder.seek(0);
      const fullSd = love.sound.newSoundData(decoder);
      expect(fullSd.getSampleCount()).toBe(4410);

      // Verify sine wave sample at index 25 (~0.5 * sin(2*pi*440*25/44100))
      const expected = Math.sin((2 * Math.PI * 440 * 25) / 44100) * 0.5;
      expect(fullSd.getSample(25)).toBeCloseTo(expected, 2);
    });
  });

  describe("love.audio (OpenAL Soft)", () => {
    it("configures listener properties, distance model, and queries capabilities", () => {
      const prevVol = love.audio.getVolume();
      love.audio.setVolume(0.75);
      expect(love.audio.getVolume()).toBeCloseTo(0.75, 4);
      love.audio.setVolume(prevVol);

      love.audio.setPosition(1, 2, 3);
      expect(love.audio.getPosition()).toEqual([1, 2, 3]);

      love.audio.setVelocity(4, 5, 6);
      expect(love.audio.getVelocity()).toEqual([4, 5, 6]);

      love.audio.setOrientation(0, 0, -1, 0, 1, 0);
      expect(love.audio.getOrientation()).toEqual([0, 0, -1, 0, 1, 0]);

      love.audio.setDopplerScale(1.5);
      expect(love.audio.getDopplerScale()).toBeCloseTo(1.5, 4);
      love.audio.setDopplerScale(1.0);

      love.audio.setDistanceModel("linear");
      expect(love.audio.getDistanceModel()).toBe("linear");
      love.audio.setDistanceModel("inverseclamped");

      expect(Array.isArray(love.audio.getRecordingDevices())).toBe(true);
      expect(typeof love.audio.isEffectsSupported()).toBe("boolean");
      expect(love.audio.getMaxSceneEffects()).toBeGreaterThanOrEqual(0);
      expect(love.audio.getMaxSourceEffects()).toBeGreaterThanOrEqual(0);
    });

    it("plays, pauses, stops, clones static/stream/queueable Sources and applies filters/effects", () => {
      const wavBuf = createTestWav(22050, 44100, 1, 16, 440);
      const fd = love.filesystem.newFileData(wavBuf, "beep.wav");
      const sd = love.sound.newSoundData(fd);

      const src = love.audio.newSource(sd);
      expect(src.type()).toBe("Source");
      expect(src.getType()).toBe("static");
      expect(src.getChannelCount()).toBe(1);
      expect(src.getDuration("seconds")).toBeCloseTo(0.5, 2);

      // Mute so tests are silent on developer speakers
      src.setVolume(0);
      expect(src.getVolume()).toBeCloseTo(0, 4);
      src.setPitch(1.25);
      expect(src.getPitch()).toBeCloseTo(1.25, 4);
      src.setLooping(true);
      expect(src.isLooping()).toBe(true);
      src.setRelative(true);
      expect(src.isRelative()).toBe(true);
      src.setPosition(1, 2, 3);
      expect(src.getPosition()).toEqual([1, 2, 3]);

      expect(src.play()).toBe(true);
      expect(src.isPlaying()).toBe(true);
      expect(love.audio.getActiveSourceCount()).toBeGreaterThanOrEqual(1);
      expect(love.audio.getActiveSources().length).toBeGreaterThanOrEqual(1);

      // Pause all returns paused sources array
      const paused = love.audio.pause();
      expect(Array.isArray(paused)).toBe(true);
      expect(src.isPlaying()).toBe(false);

      // Array play + stop
      love.audio.play([src]);
      expect(src.isPlaying()).toBe(true);
      love.audio.stop([src]);
      expect(src.isPlaying()).toBe(false);

      // Filter & Effect support (OpenAL Soft EFX)
      if (love.audio.isEffectsSupported()) {
        expect(src.setFilter({ type: "lowpass", volume: 0.8, highgain: 0.5 })).toBe(true);
        const f = src.getFilter();
        expect(f).not.toBeNull();
        expect(f.type).toBe("lowpass");
        expect(f.highgain).toBeCloseTo(0.5, 2);
        src.setFilter();
        expect(src.getFilter()).toBeNull();

        expect(love.audio.setEffect("reverb1", { type: "reverb", decaytime: 1.5 })).toBe(true);
        expect(love.audio.getActiveEffects()).toContain("reverb1");
        expect(src.setEffect("reverb1", true)).toBe(true);
        expect(src.getActiveEffects()).toContain("reverb1");
        love.audio.setEffect("reverb1", false);
      }

      // Queueable source
      const qsrc = love.audio.newQueueableSource(44100, 16, 1, 4);
      expect(qsrc.getType()).toBe("queue");
      expect(qsrc.getFreeBufferCount()).toBe(4);
      qsrc.setVolume(0);
      expect(qsrc.queue(sd)).toBe(true);
      expect(qsrc.getFreeBufferCount()).toBe(3);
      qsrc.stop();

      // Stream source
      const streamSrc = love.audio.newSource(fd, "stream");
      expect(streamSrc.getType()).toBe("stream");
      streamSrc.stop();
    });
  });

  describe("love.joystick & love.touch", () => {
    it("queries joysticks and manages SDL gamepad mappings", () => {
      const count = love.joystick.getJoystickCount();
      const list = love.joystick.getJoysticks();
      expect(Array.isArray(list)).toBe(true);
      expect(list.length).toBe(count);

      const testGuid = "03000000de280000ff11000001000000";
      const ok = love.joystick.setGamepadMapping(testGuid, "a", "button", 1);
      expect(ok).toBe(true);
      const mappingStr = love.joystick.getGamepadMappingString(testGuid);
      expect(typeof mappingStr).toBe("string");
      expect(mappingStr).toContain(testGuid);

      const saved = love.joystick.saveGamepadMappings();
      expect(typeof saved).toBe("string");
      expect(saved.length).toBeGreaterThan(0);
    });

    it("exposes love.touch.getTouches()", () => {
      const touches = love.touch.getTouches();
      expect(Array.isArray(touches)).toBe(true);
    });
  });

  describe("love.video & full Phase 3 boot integration", () => {
    it("opens love.video and rejects invalid video streams cleanly without crashing", () => {
      expect(typeof love.video.newVideoStream).toBe("function");
      expect(() => love.video.newVideoStream("nonexistent.ogv")).toThrow();
    });

    it("boots a game with all Phase 3 modules enabled (sound, audio, joystick, touch, video, graphics)", () => {
      const out = execFileSync(
        process.execPath,
        [
          "--input-type=module",
          "-e",
          `
          import love from "./packages/love/src/index.ts";
          let info = {};
          love.conf = (t) => {
            t.window.width = 240;
            t.window.height = 160;
            t.window.vsync = 0;
          };
          love.load = () => {
            const sd = love.sound.newSoundData(256, 44100, 16, 1);
            const src = love.audio.newSource(sd);
            src.setVolume(0);
            src.play();
            const playing = src.isPlaying();
            src.stop();

            info = {
              hasSound: Boolean(love.sound),
              hasAudio: Boolean(love.audio),
              hasJoystick: Boolean(love.joystick),
              hasTouch: Boolean(love.touch),
              hasVideo: Boolean(love.video),
              hasNewVideo: typeof love.graphics.newVideo === "function",
              hasInternalNewVideo: typeof love.graphics._newVideo === "function",
              playing,
              touches: love.touch.getTouches().length,
              joysticks: love.joystick.getJoystickCount(),
            };
            love.event.quit(0);
          };
          const code = await love.bootAndRun([]);
          console.log(JSON.stringify({ code, info }));
          process.exit(code);
          `,
        ],
        { encoding: "utf8", timeout: 15000 }
      ).trim();

      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed.code).toBe(0);
      expect(parsed.info).toMatchObject({
        hasSound: true,
        hasAudio: true,
        hasJoystick: true,
        hasTouch: true,
        hasVideo: true,
        hasNewVideo: true,
        hasInternalNewVideo: true,
        playing: true,
        touches: 0,
      });
    });
  });
});
