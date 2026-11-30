#!/usr/bin/env node
// audio-plugins#397: summarise line coverage per plugin.
//
//   node scripts/coverage/summarise.mjs <report> [<report> ...] [--markdown out.md] [--json out.json]
//
// Each report is a Cobertura XML file (from Microsoft.CodeCoverage.Console on Windows, or from llvm-cov via
// scripts/coverage/llvm-to-cobertura on macOS), named <plugin>.cobertura.xml. A plugin's figure counts the lines of its own
// Source folder; shared/Source is reported once, from all the reports together (a line counts as run if any plugin's tests
// ran it). JUCE, the tests themselves and generated code are left out.
import fs from 'node:fs';
import path from 'node:path';

const args = process.argv.slice(2);
const opt = (name) => { const i = args.indexOf(name); return i >= 0 ? args.splice(i, 2)[1] : null; };
const markdownOut = opt('--markdown'), jsonOut = opt('--json');
const reports = args;
if (reports.length === 0) { console.error('usage: summarise.mjs <plugin>.cobertura.xml ...'); process.exit(2); }

const norm = (p) => p.replace(/\\/g, '/');
const repoMarker = (file) => {
  const f = norm(file);
  const m = f.match(/(?:^|\/)((?:eq|analog-compressor|maximiser|compressor|optical-leveller|pultec-eq|bus-compressor|analog-desk|plugin-analyzer|audio-analyzer|shared)\/Source\/.+)$/);
  return m ? m[1] : null;
};

// file -> Map(line -> hit)
const byFile = new Map();
const perReportFiles = new Map();
for (const report of reports) {
  const plugin = path.basename(report).replace(/\.cobertura\.xml$|\.lcov$/, '');
  const text = fs.readFileSync(report, 'utf8');
  const files = new Set();
  if (report.endsWith('.lcov')) {
    // LCOV (llvm-cov export -format=lcov): SF:<file>, then DA:<line>,<hits>, then end_of_record.
    let lines = null;
    for (const row of text.split(/\r?\n/)) {
      if (row.startsWith('SF:')) {
        const rel = repoMarker(row.slice(3));
        lines = rel ? (byFile.get(rel) ?? new Map()) : null;
        if (rel) { byFile.set(rel, lines); files.add(rel); }
      } else if (row.startsWith('DA:') && lines) {
        const [n, hits] = row.slice(3).split(',').map(Number);
        lines.set(n, (lines.get(n) ?? false) || hits > 0);
      }
    }
    perReportFiles.set(plugin, files);
    continue;
  }
  const xml = text;
  const classRe = /<class\b[^>]*\bfilename="([^"]+)"[^>]*>([\s\S]*?)<\/class>/g;
  let c;
  while ((c = classRe.exec(xml))) {
    const rel = repoMarker(c[1]);
    if (!rel) continue;
    files.add(rel);
    const lines = byFile.get(rel) ?? new Map();
    const lineRe = /<line\b[^>]*\bnumber="(\d+)"[^>]*\bhits="(\d+)"/g;
    let l;
    while ((l = lineRe.exec(c[2]))) {
      const n = Number(l[1]), hit = Number(l[2]) > 0;
      lines.set(n, (lines.get(n) ?? false) || hit);
    }
    byFile.set(rel, lines);
  }
  perReportFiles.set(plugin, files);
}

const tally = (filter) => {
  let total = 0, run = 0;
  const files = [];
  for (const [file, lines] of byFile) {
    if (!filter(file)) continue;
    let t = 0, r = 0;
    for (const hit of lines.values()) { t++; if (hit) r++; }
    total += t; run += r;
    files.push({ file, total: t, run: r, percent: t ? (100 * r) / t : 100 });
  }
  files.sort((a, b) => a.percent - b.percent);
  return { total, run, percent: total ? (100 * run) / total : 0, files };
};

const rows = [];
for (const plugin of [...perReportFiles.keys()].sort()) {
  const t = tally((f) => f.startsWith(`${plugin}/Source/`));
  rows.push({ name: plugin, ...t });
}
const shared = tally((f) => f.startsWith('shared/Source/'));
rows.push({ name: 'shared (all plugins together)', ...shared });

const pct = (x) => `${x.toFixed(1)} %`;
let md = '| Code | Lines | Lines run by the tests | Line coverage | Least covered file |\n|---|---:|---:|---:|---|\n';
for (const r of rows) {
  const worst = r.files[0];
  md += `| ${r.name} | ${r.total} | ${r.run} | ${pct(r.percent)} | ${worst ? `${worst.file} (${pct(worst.percent)})` : ''} |\n`;
}
console.log(md);
if (markdownOut) fs.writeFileSync(markdownOut, md);
if (jsonOut) fs.writeFileSync(jsonOut, JSON.stringify(rows, null, 2) + '\n');
