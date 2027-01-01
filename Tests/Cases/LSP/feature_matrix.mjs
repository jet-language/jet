// One real editor session. A row names both a feature and the assertion
// exercising it; a successful neighboring request cannot cover that row.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
import { session } from './stdio.mjs';

const matrix = readFileSync(new URL('./lsp-feature-construct-matrix.tsv', import.meta.url), 'utf8');
const rows = matrix.trim().split(/\r?\n/).slice(1).map(line => line.split('\t'));
const passed = new Set();
const lib = pathToFileURL('lib.jet').href;
const main = pathToFileURL('main.jet').href;
const gen = pathToFileURL('.jet/generated/gen.jet').href;
const point = (line, character) => ({ line, character });
const at = (uri, line, character) => ({ textDocument: { uri }, position: point(line, character) });
const loc = (uri, line, col, width) => ({ uri, range: { start: point(line, col), end: point(line, col + width) } });
const sorted = locations => locations.map(({ uri, range }) => [uri, range.start.line, range.start.character,
  range.end.line, range.end.character].join(':')).sort();

await session('.', async ({ request, send, open, publications }) => {
  const versions = new Map();
  for (const uri of [lib, main, gen]) {
    const publication = await open(uri, readFileSync(new URL(uri), 'utf8'));
    assert.equal(publication.version, 1);
    assert.deepEqual(publication.diagnostics.filter(d => d.severity === 1), []);
    versions.set(uri, 1);
  }
  const query = (method, params, error) => request(`textDocument/${method}`, params, error);

  // Definition, references and every versioned rename edit must refer to
  // exactly the same declaration and uses, including the negative space.
  async function symbol(key, use, signature, sites, broken = false) {
    const hover = await query('hover', use);
    assert(hover.contents.value.includes(signature), hover.contents.value);
    assert.deepEqual(hover.range, sites[1].range);
    passed.add(`hover:${key}`);
    assert.deepEqual(await query('definition', use), sites[0]);
    passed.add(`definition:${key}`);
    const refs = await query('references', { ...use, context: { includeDeclaration: true } });
    assert.deepEqual(sorted(refs), sorted(sites));
    passed.add(`references:${key}`);
    if (!broken) {
      const prepared = await query('prepareRename', use);
      assert.deepEqual(prepared.range, sites[1].range);
      const { start, end } = prepared.range;
      const source = readFileSync(new URL(sites[0].uri), 'utf8').split('\n')[sites[0].range.start.line];
      const column = sites[0].range.start.character;
      assert.equal(prepared.placeholder, source.slice(column, column + end.character - start.character));
    }
    const rename = await query('rename', { ...use, newName: 'changed' }, broken ? -32803 : undefined);
    if (!broken) {
      const edits = rename.documentChanges.flatMap(({ textDocument, edits }) => {
        assert.equal(textDocument.version, versions.get(textDocument.uri));
        return edits.map(({ newText, range }) => {
          assert.equal(newText, 'changed');
          return { uri: textDocument.uri, range };
        });
      });
      assert.deepEqual(sorted(edits), sorted(sites));
    }
    passed.add(`rename:${key}`);
  }
  async function completion(key, cursor, label, detail) {
    const { items } = await query('completion', cursor);
    const matches = items.filter(item => item.label === label);
    assert.equal(matches.length, 1, `${key}: ${JSON.stringify(items)}`);
    assert.match(matches[0].detail, detail);
    passed.add(`completion:${key}`);
  }
  async function implementation(key, cursor, lines) {
    const result = await query('implementation', cursor);
    assert.deepEqual(sorted(result), sorted(lines.map(line => loc(lib, line, 9, 11))));
    passed.add(`implementation:${key}`);
  }
  async function calls(key, cursor, name, caller, sites) {
    const [item] = await query('prepareCallHierarchy', cursor);
    assert.equal(item.name, name);
    assert.equal(item.uri, sites[0].uri);
    assert.deepEqual(item.selectionRange, sites[0].range);
    const incoming = await request('callHierarchy/incomingCalls', { item });
    assert.equal(incoming.length, 1);
    assert.equal(incoming[0].from.name, caller);
    const ranges = incoming[0].fromRanges.map(range => ({ uri: incoming[0].from.uri, range }));
    assert.deepEqual(sorted(ranges), sorted(sites.slice(1)));
    passed.add(`hierarchy:${key}`);
  }
  const impls = [7, 12, 17];
  for (const [name, kind, line, col, decl, impl] of [
    ['Mode', 'enum', 2, 36, 4, 7], ['Box', 'struct', 3, 13, 10, 12], ['Meter', 'struct', 2, 19, 15, 17],
  ]) {
    const use = at(main, line, col + 1);
    const sites = [loc(lib, decl, 0, name.length), loc(main, line, col, name.length)];
    if (name === 'Meter') sites.push(loc(main, 13, 18, 5));
    await symbol(name, use, `${name}: ${kind}`, sites);
    await implementation(name, use, [impl]);
    const [type] = await query('prepareTypeHierarchy', use);
    assert.equal(type.data.identity, `type:lib.${name}`);
    const parents = await request('typeHierarchy/supertypes', { item: type });
    assert(parents.some(parent => parent.uri === lib && parent.data.identity === 'type:lib.Describable'));
    passed.add(`hierarchy:${name}`);
  }
  await symbol('Fast', at(main, 4, 18), 'Mode.Fast',
    [loc(lib, 5, 4, 4), loc(main, 4, 16, 4), loc(main, 13, 46, 4)]);
  await symbol('field', at(main, 3, 33), 'value: Int',
    [loc(lib, 16, 4, 5), loc(main, 3, 31, 5)]);
  const trait = at(lib, 7, 11);
  await symbol('trait', trait, 'Describable: trait', [loc(lib, 0, 0, 11), ...impls.map(line => loc(lib, line, 9, 11))]);
  await implementation('trait', trait, impls);
  const [contract] = await query('prepareTypeHierarchy', trait);
  const children = await request('typeHierarchy/subtypes', { item: contract });
  assert.deepEqual(children.map(c => c.data.identity).sort(), ['type:lib.Box', 'type:lib.Meter', 'type:lib.Mode']);
  passed.add('hierarchy:trait');
  await completion('trait', at(main, 3, 31), 'describe', /Describable/);
  await completion('Mode', at(main, 4, 9), 'mode', /lib\.Mode/);
  await completion('Meter', at(main, 3, 31), 'value', /Meter/);
  await completion('Box', at(main, 4, 46), 'value', /Box/);
  const wrapper = await query('signatureHelp', at(main, 13, 45));
  assert.equal(wrapper.activeParameter, 1);
  assert.deepEqual(wrapper.signatures[0].parameters.map(p => p.label), ['m: lib.Meter', 'mode: lib.Mode']);
  passed.add('signature_and_diagnostics:Meter');
  passed.add('signature_and_diagnostics:Mode');
  assert.match((await query('hover', trait)).contents.value, /describe: fn\(\) (?:->|-&gt;) String/);
  passed.add('signature_and_diagnostics:trait');

  const local = at(main, 10, 14);
  await symbol('local', local, 'compute: Int', [loc(main, 9, 4, 7), loc(main, 10, 11, 7)]);
  await implementation('local', local, []);
  assert.equal(await query('prepareCallHierarchy', local), null);
  assert.equal(await query('prepareTypeHierarchy', local), null);
  passed.add('hierarchy:local');
  assert.equal(await query('signatureHelp', local), null);
  passed.add('signature_and_diagnostics:local');

  const helper = at(gen, 3, 25);
  const generated = [loc(gen, 0, 0, 10), loc(gen, 3, 22, 10)];
  await symbol('generated', helper, 'Origin: generated module', generated);
  await calls('generated', helper, 'gen_helper', 'invoke', generated);
  await completion('generated', helper, 'gen_helper', /gen_helper/);
  await implementation('generated', helper, []);
  const signature = await query('signatureHelp', at(gen, 3, 33));
  assert.match(signature.signatures[0].label, /gen_helper: fn\(\)/);
  passed.add('signature_and_diagnostics:generated');

  // Move both calls down a line *and* break the addition. Repair without
  // moving them back. Stale positions, stale successes and stale failures
  // are therefore distinguishable from the checked state at each step.
  for (const version of [1, 2, 3]) {
    const broken = version === 2;
    const shift = version === 1 ? 0 : 1;
    const key = broken ? 'broken' : 'import';
    if (version > 1) {
      const contentChanges = broken ? [
        { range: loc(main, 5, 29, 1).range, text: '"bad"' },
        { range: loc(main, 0, 0, 0).range, text: '\n' },
      ] : [{ range: loc(main, 6, 29, 5).range, text: '1' }];
      send('textDocument/didChange', { textDocument: { uri: main, version }, contentChanges });
      versions.set(main, version);
    }
    const call = at(main, 4 + shift, 36);
    const sites = [loc(lib, 24, 0, 7), loc(main, 4 + shift, 34, 7), loc(main, 5 + shift, 8, 7)];
    await symbol(key, call, 'compute: fn(x: Int)', sites, broken);
    const publication = publications.get(main);
    assert.equal(publication.version, version);
    const errors = publication.diagnostics.filter(d => d.severity === 1);
    assert.deepEqual(errors.map(d => d.code), broken ? ['E0109'] : []);
    if (broken) assert.equal(errors[0].range.start.line, 6);
    await calls(key, call, 'compute', 'wrapper', sites);
    await implementation(key, at(main, 2 + shift, 21), [17]);
    await completion(key, at(main, 3 + shift, 31), 'describe', /Describable/);
    const help = await query('signatureHelp', at(main, 4 + shift, 44));
    assert.equal(help.signatures[help.activeSignature].parameters[help.activeParameter].label, 'x: Int');
    passed.add(`signature_and_diagnostics:${key}`);
    if (!broken) passed.add('signature_and_diagnostics:Box');
  }
  await completion('local', at(main, 11, 14), 'compute', /^compute: Int$/);
});

// An open file under .jet/generated/ alone cannot prove build-plan
// identity. Here only the caller is open; the declaration exists solely
// in the checked graph, and cannot be edited as a hand-written source.
process.chdir('build-graph');
await session('.', async ({ request, open }) => {
  const source = pathToFileURL('main.jet').href;
  const output = pathToFileURL('.jet/generated/main/made.jet').href;
  const use = at(source, 8, 21);
  const decl = loc(output, 0, 0, 15);
  const call = loc(source, 8, 18, 15);
  const published = await open(source, readFileSync('main.jet', 'utf8'));
  assert.equal(published.version, 1);
  assert.deepEqual(published.diagnostics.filter(d => d.severity === 1), []);
  const hover = await request('textDocument/hover', use);
  assert.deepEqual(hover.range, call.range);
  assert.match(hover.contents.value, /Origin: generated module .*\/\.jet\/generated\/main\/made\.jet/);
  passed.add('hover:build');
  assert.deepEqual(await request('textDocument/definition', use), decl);
  passed.add('definition:build');
  const refs = await request('textDocument/references', { ...use, context: { includeDeclaration: true } });
  assert.deepEqual(sorted(refs), sorted([decl, call]));
  passed.add('references:build');
  await request('textDocument/prepareRename', use, -32803);
  await request('textDocument/rename', { ...use, newName: 'changed' }, -32803);
  passed.add('rename:build');
  assert.deepEqual(await request('textDocument/implementation', use), []);
  passed.add('implementation:build');
  const help = await request('textDocument/signatureHelp', at(source, 8, 34));
  assert.equal(help.signatures[0].label, 'generated_value: fn() -> String');
  passed.add('signature_and_diagnostics:build');
  const [item] = await request('textDocument/prepareCallHierarchy', use);
  assert.equal(item.uri, output);
  assert.deepEqual(item.selectionRange, decl.range);
  const incoming = await request('callHierarchy/incomingCalls', { item });
  assert.equal(incoming.length, 1);
  assert.equal(incoming[0].from.uri, source);
  assert.equal(incoming[0].from.name, 'run');
  assert.deepEqual(incoming[0].fromRanges, [call.range]);
  passed.add('hierarchy:build');
  const { items } = await request('textDocument/completion', use);
  assert.deepEqual(items.filter(i => i.label === 'generated_value').map(i => i.detail),
    ['generated_value: fn() -> String']);
  passed.add('completion:build');
});

const subjects = {
  functions_and_calls: 'generated',
  structs_fields_and_methods: 'Meter',
  enums_and_variants: 'Mode',
  traits_and_impls: 'trait',
  generics_and_aliases: 'Box',
  cross_file_imports: 'import',
  shadowing_and_locals: 'local',
  generated_and_foreign_origins: 'build',
  broken_incremental_edits: 'broken',
};
for (const [feature, construct, status, witness, reason] of rows) {
  assert.equal(status, 'applicable');
  assert.equal(witness, `lsp_feature_construct_matrix.case#${feature}/${construct}`);
  assert(passed.has(`${feature}:${subjects[construct]}`), `missing witness: ${feature} x ${construct}: ${reason}`);
  console.log(`passed ${feature}/${construct}`);
}
console.log(`${rows.length} cells accounted for`);
