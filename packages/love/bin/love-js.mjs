#!/usr/bin/env node
/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { existsSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const __dirname = dirname(fileURLToPath(import.meta.url));
const lovePackageDir = resolve(__dirname, "..");
const workspaceRoot = resolve(lovePackageDir, "../..");

const useDist = existsSync(resolve(lovePackageDir, "dist/index.js"));
const entryDir = useDist ? "dist" : "src";
const ext = useDist ? "js" : "ts";

const { default: love } = await import(`../${entryDir}/index.${ext}`);
const { runCli } = await import(`../${entryDir}/cli.${ext}`);

await runCli(love, workspaceRoot, lovePackageDir);
