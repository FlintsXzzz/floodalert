// Contract tests for scripts/github-coordination.js. A fake `gh` executable on
// PATH serves fixture issues and records every write call to an argv log.
'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { spawnSync } = require('node:child_process');

const root = path.resolve(__dirname, '..', '..');
const scriptPath = path.join(root, 'scripts', 'github-coordination.js');

// Written to a temp dir at runtime and made executable; it is driven by
// GH_COORD_FIXTURE (issue data) and GH_COORD_LOG (argv append log).
const SHIM_SOURCE = [
  '#!/usr/bin/env node',
  "'use strict';",
  "const fs = require('node:fs');",
  'const args = process.argv.slice(2);',
  "const fixture = JSON.parse(fs.readFileSync(process.env.GH_COORD_FIXTURE, 'utf8'));",
  'const issues = Array.isArray(fixture) ? fixture : (fixture.issues || []);',
  "if (args[0] === 'issue' && (args[1] === 'edit' || args[1] === 'comment')) {",
  "  fs.appendFileSync(process.env.GH_COORD_LOG, JSON.stringify(args) + '\\n');",
  "  process.stdout.write('ok\\n');",
  '  process.exit(0);',
  '}',
  "if (args[0] === 'issue' && args[1] === 'view') {",
  '  const wanted = Number(args[2]);',
  '  const found = issues.find(item => Number(item.number) === wanted);',
  "  if (!found) { process.stderr.write('no such issue\\n'); process.exit(1); }",
  '  process.stdout.write(JSON.stringify(found));',
  '  process.exit(0);',
  '}',
  "if (args[0] === 'issue' && args[1] === 'list') {",
  '  process.stdout.write(JSON.stringify(issues));',
  '  process.exit(0);',
  '}',
  "process.stderr.write('unexpected gh args: ' + args.join(' ') + '\\n');",
  'process.exit(1);',
  '',
].join('\n');

function issue(number, options = {}) {
  return {
    number,
    title: options.title || `Issue ${number}`,
    body: options.body || '',
    url: `https://github.com/o/r/issues/${number}`,
    state: options.state || 'CLOSED',
    labels: options.labels || [],
    author: { login: options.author || 'tester' },
    updatedAt: '2026-01-01T00:00:00.000Z',
    assignees: [],
  };
}

function coordinationBody(overrides = {}) {
  const state = {
    schemaVersion: 'ecc.github.coordination.v1',
    kind: 'epic',
    status: 'claimed',
    owner: 'tester',
    branch: null,
    validation: 'pending',
    review: 'not-requested',
    project: { state: 'backlog', fields: {} },
    dependencies: [11, 12],
    tasks: [],
    labels: ['epic'],
    lastAction: 'sync',
    ...overrides,
  };
  return [
    'Epic description.',
    '',
    '<!-- ecc-coordination:start -->',
    '```json',
    JSON.stringify(state, null, 2),
    '```',
    '<!-- ecc-coordination:end -->',
    '',
  ].join('\n');
}

function epicAndDependencies(overrides = {}, dep12State = 'CLOSED') {
  return [
    issue(10, { body: coordinationBody(overrides), state: 'OPEN', labels: ['epic'] }),
    issue(11),
    issue(12, { state: dep12State }),
  ];
}

function harness(t, issues) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'fa-ghcoord-'));
  const shimPath = path.join(dir, 'gh');
  const fixturePath = path.join(dir, 'fixture.json');
  const logPath = path.join(dir, 'gh.log');
  fs.writeFileSync(shimPath, SHIM_SOURCE, 'utf8');
  fs.chmodSync(shimPath, 0o755);
  fs.writeFileSync(fixturePath, JSON.stringify(issues), 'utf8');

  const env = { ...process.env };
  delete env.ECC_GH_SHIM;
  env.PATH = `${dir}${path.delimiter}${env.PATH || ''}`;
  env.GH_COORD_FIXTURE = fixturePath;
  env.GH_COORD_LOG = logPath;
  t.after(() => fs.rmSync(dir, { recursive: true, force: true }));

  return {
    env,
    run(args) {
      return spawnSync(process.execPath, [scriptPath, ...args], { encoding: 'utf8', env });
    },
    log() {
      if (!fs.existsSync(logPath)) return [];
      return fs.readFileSync(logPath, 'utf8').split(/\r?\n/).filter(Boolean).map(line => JSON.parse(line));
    },
  };
}

function parseJson(result) {
  assert.equal(result.status, 0, `stderr: ${result.stderr}`);
  return JSON.parse(result.stdout);
}

test('--help exits 0 and prints Usage:', (t) => {
  const h = harness(t, []);
  const result = h.run(['--help']);
  assert.equal(result.status, 0, result.stderr);
  assert.match(result.stdout, /Usage:/);
});

test('missing --repo exits 1', (t) => {
  const h = harness(t, epicAndDependencies());
  const result = h.run(['validate', '10']);
  assert.equal(result.status, 1);
  assert.match(result.stderr, /Missing --repo/);
});

test('missing issue number exits 1', (t) => {
  const h = harness(t, epicAndDependencies());
  const result = h.run(['validate', '--repo', 'o/r']);
  assert.equal(result.status, 1);
  assert.match(result.stderr, /Missing issue number\./);
});

test('unknown command exits 1', (t) => {
  const h = harness(t, epicAndDependencies());
  const result = h.run(['bogus', '10', '--repo', 'o/r']);
  assert.equal(result.status, 1);
  assert.match(result.stderr, /Unknown command: bogus/);
});

test('unknown flag exits 1', (t) => {
  const h = harness(t, epicAndDependencies());
  const result = h.run(['validate', '10', '--repo', 'o/r', '--bogus']);
  assert.equal(result.status, 1);
  assert.match(result.stderr, /Unknown argument: --bogus/);
});

test('ECC_GH_SHIM is refused unless NODE_ENV=test', (t) => {
  const h = harness(t, epicAndDependencies());
  const shimPath = path.join(h.env.PATH.split(path.delimiter)[0], 'gh');
  const deniedEnv = { ...h.env, ECC_GH_SHIM: shimPath };
  delete deniedEnv.NODE_ENV;
  const denied = spawnSync(process.execPath, [scriptPath, 'validate', '10', '--repo', 'o/r', '--dry-run', '--json'], { encoding: 'utf8', env: deniedEnv });
  assert.equal(denied.status, 1);
  assert.match(denied.stderr, /ECC_GH_SHIM is a test-only trust boundary/);
  const allowedEnv = { ...h.env, ECC_GH_SHIM: shimPath, NODE_ENV: 'test' };
  const allowed = spawnSync(process.execPath, [scriptPath, 'validate', '10', '--repo', 'o/r', '--dry-run', '--json'], { encoding: 'utf8', env: allowedEnv });
  assert.equal(allowed.status, 0, allowed.stderr);
  assert.equal(JSON.parse(allowed.stdout).ok, true);
});

test('validate --dry-run --json passes when all dependencies are closed', (t) => {
  const h = harness(t, epicAndDependencies());
  const payload = parseJson(h.run(['validate', '10', '--repo', 'o/r', '--dry-run', '--json']));
  assert.equal(payload.ok, true);
  assert.equal(payload.validation, 'passed');
  assert.deepEqual(payload.missingDependencies, []);
  assert.equal(payload.validations[0].check, 'dependencies');
  assert.equal(payload.validations[0].ok, true);
  assert.deepEqual(h.log(), []);
});

test('validate --dry-run --json fails when a dependency is still open', (t) => {
  const h = harness(t, epicAndDependencies({}, 'OPEN'));
  const result = h.run(['validate', '10', '--repo', 'o/r', '--dry-run', '--json']);
  assert.equal(result.status, 0, 'a completed validate always exits 0');
  const payload = JSON.parse(result.stdout);
  assert.equal(payload.ok, false);
  assert.equal(payload.validation, 'failed');
  assert.deepEqual(payload.missingDependencies, [12]);
  assert.deepEqual(payload.validations, [{ check: 'dependencies', ok: false, detail: '12' }]);
});

test('validate without --dry-run writes the coordination body with validation passed', (t) => {
  const h = harness(t, epicAndDependencies());
  const payload = parseJson(h.run(['validate', '10', '--repo', 'o/r', '--json']));
  assert.equal(payload.ok, true);
  const edits = h.log().filter(argv => argv[0] === 'issue' && argv[1] === 'edit');
  assert.ok(edits.length > 0, 'expected an issue edit call');
  const bodies = edits.map(argv => argv[argv.indexOf('--body') + 1]).filter(Boolean);
  assert.ok(bodies.some(body => body.includes('"validation": "passed"')),
    `expected stamped body, got: ${JSON.stringify(bodies)}`);
});

test('validate derives state when the body has no coordination block', (t) => {
  const issues = [
    issue(10, { body: 'Blocked by #11.', state: 'OPEN', labels: ['epic'] }),
    issue(11),
  ];
  const h = harness(t, issues);
  const payload = parseJson(h.run(['validate', '10', '--repo', 'o/r', '--dry-run', '--json']));
  assert.deepEqual(payload.dependencies, [11]);
  assert.equal(payload.ok, true);
  assert.equal(payload.validation, 'passed');
});

test('publish throws when validation fails', (t) => {
  const h = harness(t, epicAndDependencies({}, 'OPEN'));
  const result = h.run(['publish', '10', '--repo', 'o/r', '--json']);
  assert.equal(result.status, 1);
  assert.match(result.stderr, /not ready to publish/);
  assert.deepEqual(h.log(), []);
});

test('sync emits a collection payload and human summary', (t) => {
  const h = harness(t, epicAndDependencies());
  const payload = parseJson(h.run(['sync', '--repo', 'o/r', '--dry-run', '--json']));
  assert.equal(payload.repo, 'o/r');
  assert.equal(payload.count, 3);
  const human = h.run(['sync', '--repo', 'o/r', '--dry-run']);
  assert.equal(human.status, 0, human.stderr);
  assert.match(human.stdout, /^Repo: o\/r\nItems: 3\n/);
  assert.match(human.stdout, /- #10 /);
});

test('unblock sweeps a blocked epic whose dependencies are closed', (t) => {
  const h = harness(t, epicAndDependencies({ status: 'blocked' }));
  const payload = parseJson(h.run(['unblock', '--repo', 'o/r', '--dry-run', '--json']));
  assert.equal(payload.count, 1);
  assert.equal(payload.items[0].issueNumber, 10);
  assert.equal(payload.items[0].status, 'ready');
});

test('claim stamps owner and status', (t) => {
  const h = harness(t, epicAndDependencies({ status: 'available' }));
  const payload = parseJson(h.run([
    'claim', '10', '--repo', 'o/r', '--actor', 'alice', '--branch', 'epic-10',
    '--db', 'ignored.db', '--home', 'ignored-home', '--dry-run', '--json',
  ]));
  assert.equal(payload.action, 'claim');
  assert.equal(payload.status, 'claimed');
  assert.equal(payload.owner, 'alice');
  assert.equal(payload.branch, 'epic-10');
});

test('review and decompose report their derived state', (t) => {
  const h = harness(t, epicAndDependencies());
  const reviewed = parseJson(h.run([
    'review', '10', '--repo', 'o/r', '--review', 'approved', '--dry-run', '--json',
  ]));
  assert.equal(reviewed.status, 'ready');
  assert.equal(reviewed.review, 'approved');

  const body = `${coordinationBody()}\n## Tasks\n- [ ] first task\n- [x] second task\n`;
  const h2 = harness(t, [issue(10, { body, state: 'OPEN', labels: ['epic'] })]);
  const decomposed = parseJson(h2.run(['decompose', '10', '--repo', 'o/r', '--dry-run', '--json']));
  assert.equal(decomposed.tasks.length, 2);
  assert.equal(decomposed.tasks[0].title, 'first task');
  assert.equal(decomposed.tasks[0].done, false);
  assert.equal(decomposed.tasks[1].done, true);
});

test('parseArgs applies defaults and normalizes numeric options', () => {
  const { parseArgs } = require(scriptPath);
  const parsed = parseArgs(['node', 'script', '--repo', 'o/r', '--issue', '10', '--limit', '5']);
  assert.equal(parsed.command, 'sync');
  assert.equal(parsed.repo, 'o/r');
  assert.equal(parsed.issueNumber, 10);
  assert.equal(parsed.limit, 5);
  assert.equal(parsed.dryRun, false);
  assert.equal(parsed.json, false);
  assert.throws(() => parseArgs(['node', 'script', '--repo', 'o/r', '--nope']), /Unknown argument: --nope/);
});
