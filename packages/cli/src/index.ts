#!/usr/bin/env node
/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import love from "../../love/src/index.ts";
import { runCli } from "../../love/src/cli.ts";

const __dirname = dirname(fileURLToPath(import.meta.url));
const workspaceRoot = resolve(__dirname, "../../..");
const lovePackageDir = resolve(workspaceRoot, "packages/love");

await runCli(love, workspaceRoot, lovePackageDir);
