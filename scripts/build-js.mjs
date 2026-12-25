#!/usr/bin/env node
/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Compiles packages/love/src/**/*.ts -> packages/love/dist/**/*.js as plain ESM
// with relative .ts import specifiers rewritten to .js so @love-js/love works
// seamlessly under node_modules on Node.js 22+ without type-stripping errors.

import { mkdirSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import ts from "typescript";

const __dirname = dirname(fileURLToPath(import.meta.url));
const repoRoot = resolve(__dirname, "..");
const srcRoot = resolve(repoRoot, "packages/love/src");
const distRoot = resolve(repoRoot, "packages/love/dist");

rmSync(distRoot, { recursive: true, force: true });
mkdirSync(distRoot, { recursive: true });

function walk(dir) {
  const files = [];
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry);
    const st = statSync(full);
    if (st.isDirectory()) {
      files.push(...walk(full));
    } else if (entry.endsWith(".ts") && entry !== "nogame.custom.ts") {
      files.push(full);
    }
  }
  return files;
}

const compilerOptions = {
  target: ts.ScriptTarget.ES2022,
  module: ts.ModuleKind.ESNext,
  rewriteRelativeImportExtensions: true,
  verbatimModuleSyntax: false,
  sourceMap: false,
};

let count = 0;
for (const srcFile of walk(srcRoot)) {
  const rel = relative(srcRoot, srcFile);
  const outFile = join(distRoot, rel.replace(/\.ts$/, ".js"));
  const source = readFileSync(srcFile, "utf8");
  const result = ts.transpileModule(source, {
    fileName: srcFile,
    compilerOptions,
    reportDiagnostics: true,
  });

  const errors = (result.diagnostics ?? []).filter(
    (d) => d.category === ts.DiagnosticCategory.Error
  );
  if (errors.length > 0) {
    const msg = errors
      .map((d) => ts.flattenDiagnosticMessageText(d.messageText, "\n"))
      .join("\n");
    throw new Error(`Failed to transpile ${rel}:\n${msg}`);
  }

  mkdirSync(dirname(outFile), { recursive: true });
  writeFileSync(outFile, result.outputText, "utf8");
  count++;
}

console.log(`Compiled ${count} TypeScript runtime files into ${distRoot}`);
