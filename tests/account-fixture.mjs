import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const execute = promisify(execFile);
const binary = fileURLToPath(new URL('../build/world/native/world_account_fixture', import.meta.url));

export async function accountFixture(database, username, password = 'test-password') {
  const { stdout } = await execute(binary, [path.resolve(database), username, password]);
  return JSON.parse(stdout);
}
