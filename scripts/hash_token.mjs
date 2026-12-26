#!/usr/bin/env node
// Genera un token aleatorio para el dispositivo y su SHA-256.
// Uso: node scripts/hash_token.mjs [token existente]
import { createHash, randomBytes } from "node:crypto";

const token = process.argv[2] ?? randomBytes(32).toString("base64url");
const hash = createHash("sha256").update(token).digest("hex");

console.log(`Token (va en firmware, secrets.h): ${token}`);
console.log(`Hash  (va en devices.token_hash):  ${hash}`);
