#!/usr/bin/env python3
"""Classify an exported EasyEDA BOM using exact-ID JLCPCB/community records.

Read-only catalogue audit; never chooses substitutions or edits CAD. Missing
classification stays Unknown, never becomes Extended through a false default.
"""
import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import time
import urllib.parse
import urllib.request


def lookup(code):
    url = 'https://jlcsearch.tscircuit.com/api/search?' + urllib.parse.urlencode({'q': code, 'limit': 20, 'full': 'true'})
    req = urllib.request.Request(url, headers={'User-Agent': 'MD-controller-BOM-audit/1.0'})
    with urllib.request.urlopen(req, timeout=20) as response:
        payload = json.load(response)
    matches = [x for x in payload.get('components', []) if str(x.get('lcsc')) == code[1:]]
    if len(matches) != 1:
        return {'status': 'Unknown', 'reason': 'No unique exact LCSC-ID match', 'source': url}
    row = matches[0]
    flag = row.get('is_basic')
    status = 'Basic' if flag is True else 'Extended' if flag is False else 'Unknown'
    return {'status': status, 'mpn': row.get('mfr'), 'package': row.get('package'),
            'preferred': row.get('is_preferred'), 'stock': row.get('stock'),
            'price_usd': row.get('price'), 'source': url}


def official_lookup(code):
    url = 'https://jlcpcb.com/partdetail/' + code
    request = urllib.request.Request(url, headers={'User-Agent': 'Mozilla/5.0'})
    with urllib.request.urlopen(request, timeout=20) as response:
        html = response.read().decode('utf-8')
    chunks = []
    for match in re.finditer(r'self\.__next_f\.push\((\[.*?\])\)</script>', html):
        try:
            value = json.loads(match.group(1))
            if len(value) > 1 and isinstance(value[1], str):
                chunks.append(value[1])
        except (ValueError, TypeError):
            continue
    stream = ''.join(chunks).replace('\\', '')
    records = []
    for match in re.finditer(r'[0-9a-f]+:\{', stream):
        try:
            value = json.JSONDecoder().raw_decode(stream, match.end() - 1)[0]
            if value.get('componentCode') == code:
                records.append(value)
        except (ValueError, AttributeError):
            continue
    classified = [v for v in records if v.get('componentLibraryType') in ('base', 'expand')]
    if not classified or len({v['componentLibraryType'] for v in classified}) != 1:
        raise ValueError('No unambiguous official classification for exact C-code')
    row = classified[0]
    result = {'status': {'base': 'Basic', 'expand': 'Extended'}[row['componentLibraryType']],
              'mpn': row.get('componentModelEn'), 'source': url, 'official': True}
    for record in records:
        for field, target in [('overseasStockCount', 'overseas_stock'), ('canPresaleNumber', 'orderable')]:
            if record.get(field) is not None:
                result[target] = record[field]
    return result


def esc(value):
    return str('—' if value is None or value == '' else value).replace('|', '\\|').replace('\n', ' ')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bom', type=Path)
    parser.add_argument('--out', type=Path, required=True, help='Markdown report')
    parser.add_argument('--cache', type=Path, required=True, help='Dated normalized catalogue evidence')
    parser.add_argument('--refresh', action='store_true')
    parser.add_argument('--policy', type=Path, help='Owner-population rules; excludes these references from PCBA audit')
    parser.add_argument('--candidates', type=Path, help='Optional verified candidate metadata to include in report')
    parser.add_argument('--official', action='store_true', help='Verify exact official JLCPCB product records')
    args = parser.parse_args()
    raw = args.bom.read_bytes()
    text = raw.decode('utf-8-sig')
    reader = csv.DictReader(text.splitlines(), delimiter='\t' if '\t' in text.splitlines()[0] else ',')
    rows = [r for r in reader if r.get('Designator')]
    exported_groups = len(rows)
    owner_rows = []
    if args.policy:
        policy = json.loads(args.policy.read_text(encoding='utf-8'))['owner_population']
        pattern = re.compile(policy['designator_pattern'])
        assembly_rows = []
        for row in rows:
            refs = [r.strip() for r in row['Designator'].split(',')]
            for owner, destination in [(True, owner_rows), (False, assembly_rows)]:
                subset = [r for r in refs if bool(pattern.fullmatch(r)) == owner]
                if subset:
                    destination.append({**row, 'Designator': ','.join(subset), 'Quantity': str(len(subset))})
        rows = assembly_rows
    codes = sorted({r['Supplier Part'].strip().upper() for r in rows if re.fullmatch(r'C\d+', r.get('Supplier Part', '').strip(), re.I)})
    cache = {} if args.refresh or not args.cache.exists() else json.loads(args.cache.read_text(encoding='utf-8')).get('parts', {})
    today = datetime.now(timezone.utc).date().isoformat()
    for code in codes:
        if code in cache and cache[code].get('checked') == today and cache[code].get('status') != 'Unknown' and (not args.official or cache[code].get('official')):
            continue
        try:
            if args.official:
                prior = cache.get(code, {})
                official = official_lookup(code)
                cache[code] = {**prior, **official}
                cache[code].pop('reason', None)
            else:
                cache[code] = lookup(code)
        except Exception as exc:
            prior = cache.get(code, {})
            cache[code] = {**prior, 'reason': f'{type(exc).__name__}: {exc}', 'official_error': bool(args.official)}
            cache[code].setdefault('status', 'Unknown')
        cache[code]['checked'] = today
        print(code, cache[code]['status'], cache[code].get('mpn', ''), flush=True)
        time.sleep(0.5)
    args.cache.parent.mkdir(parents=True, exist_ok=True)
    args.cache.write_text(json.dumps({'checked': today, 'bom_sha256': hashlib.sha256(raw).hexdigest(), 'parts': cache}, indent=2) + '\n', encoding='utf-8')
    lines = ['# JLCPCB assembly classification', '', f'Checked {today}. Source BOM: `{args.bom.name}` (SHA-256 `{hashlib.sha256(raw).hexdigest()[:12]}`).', '',
        'Classifications use exact official JLCPCB product records where available; rows marked community-only are provisional jlcsearch matches. This is not a final assembly quote. Stock/classification and service eligibility can change; verify in the quote before ordering. Preferred Extended is still Extended.', '',
        'Only JLCPCB-populated references are counted below; owner-installed items are listed separately. Unassigned means no exact catalogue part selected. The original complete hardware export is unchanged. Classification is not approval of substitutions.', '',
        '| Qty | Designators | Value / selected part | C-code | Class | Evidence |',
        '| ---: | --- | --- | --- | --- | --- |']
    totals = {}
    for row in rows:
        code = row.get('Supplier Part', '').strip().upper()
        item = cache.get(code, {})
        status = item.get('status', 'External' if row.get('Comment') == 'Daisy_Seed' else 'Unassigned')
        expected = row.get('Manufacturer Part', '').strip()
        if item.get('mpn') and expected and item['mpn'].casefold() != expected.casefold():
            status = 'Review identity'
        qty = int(row['Quantity'])
        totals[status] = totals.get(status, 0) + qty
        ref = f'[{code}](https://jlcpcb.com/partdetail/{code})' if code else '—'
        lines.append('| ' + ' | '.join([str(qty), esc(row['Designator']), esc(expected or row.get('Value') or row.get('Comment')), ref, status, 'JLCPCB' if item.get('official') else 'Community only' if item else '—']) + ' |')
    lines += ['', '## Totals', '', ', '.join(f'**{v} {k}**' for k, v in sorted(totals.items())) + f' across {len(rows)} JLCPCB groups ({exported_groups} original hardware groups).', '',
              '## Refresh', '', '`python3 scripts/hardware/audit_jlc_bom.py docs/hardware/tasks/schematic/evidence/04_MD-01_bom.csv --out docs/hardware/jlc-assembly.md --cache docs/hardware/sourcing/jlc-classification.json --official --refresh --policy docs/hardware/sourcing/assembly-policy.json --candidates docs/hardware/sourcing/basic-candidates.json`', '',
              'Normalized exact-ID evidence and lookup dates are in `sourcing/jlc-classification.json`. Keep the original schematic export unchanged.']
    if owner_rows:
        lines += ['', '## Owner-installed — excluded from JLCPCB BOM/placement', '',
            '| Qty | Designators | Part |', '| ---: | --- | --- |']
        for row in owner_rows:
            lines.append('| ' + ' | '.join([row['Quantity'], esc(row['Designator']), esc(row.get('Manufacturer Part') or row.get('Comment'))]) + ' |')
        lines += ['', f"**{sum(int(r['Quantity']) for r in owner_rows)} owner-installed instances**. Keep these in the schematic and complete hardware BOM; exclude them from JLCPCB placement and parts charges."]
    if args.candidates:
        meta = json.loads(args.candidates.read_text(encoding='utf-8'))
        applied = meta.get('applied') or []
        candidates = meta.get('candidates') or []
        by_ref = {ref: row for row in rows for ref in row['Designator'].split(',')}
        if applied:
            applied_refs = [ref for item in applied for ref in item['designators']]
            if len(applied_refs) != len(set(applied_refs)):
                raise ValueError('Applied references overlap')
            if not set(applied_refs) <= by_ref.keys():
                raise ValueError('Applied reference absent from JLCPCB-populated BOM')
            lines += ['', '## Applied Basic substitutions', '',
                f"Applied to the schematic and to this exported BOM on {meta.get('applied_date', '—')}. Substituting a Basic part for an Extended part removes that part type's one-off feeder fee on Economic PCBA; value, tolerance and land pattern are unchanged, so no PCB change is required. Reconfirm classification, stock and price in the assembly quote.", '',
                '| Instances | Designators | Replaced (Extended) | Now (Basic) |',
                '| ---: | --- | --- | --- |']
            applied_instances = 0
            for item in applied:
                applied_instances += item['instances']
                source = '; '.join(f"[{s['code']}](https://jlcpcb.com/partdetail/{s['code']}) / {s['mpn']}" for s in item['from'])
                target = f"[{item['to_code']}](https://jlcpcb.com/partdetail/{item['to_code']}) / {item['to_mpn']}"
                lines.append('| ' + ' | '.join([str(item['instances']), esc(','.join(item['designators'])), source, target]) + ' |')
            lines += ['', f"**{applied_instances} instances across {len(applied)} Extended part types** now use a Basic part. Every other Extended row above has no verified Basic equivalent and stays Extended."]
        stock = meta.get('applied_stock_replacements') or []
        if stock:
            stock_refs = [ref for item in stock for ref in item['designators']]
            if len(stock_refs) != len(set(stock_refs)):
                raise ValueError('Applied stock-replacement references overlap')
            if not set(stock_refs) <= by_ref.keys():
                raise ValueError('Applied stock-replacement reference absent from JLCPCB-populated BOM')
            lines += ['', '## Applied like-for-like stock replacements', '',
                'Extended-to-Extended changes made only to make a part obtainable. They do not reduce the feeder-fee count and are not Basic substitutions.', '',
                '| Instances | Designators | Replaced | Now | Why |',
                '| ---: | --- | --- | --- | --- |']
            for item in stock:
                source = (f"[{item['from_code']}](https://jlcpcb.com/partdetail/{item['from_code']}) / "
                          f"{item['from_mpn']} (stock {item.get('from_stock', '?')})")
                target = (f"[{item['to_code']}](https://jlcpcb.com/partdetail/{item['to_code']}) / "
                          f"{item['to_mpn']} (stock {item.get('to_stock', '?')})")
                lines.append('| ' + ' | '.join([str(item['instances']), esc(','.join(item['designators'])),
                    source, target, esc(item['qualification'])]) + ' |')
        assigned = meta.get('assigned') or []
        if assigned:
            assigned_refs = [ref for item in assigned for ref in item['designators']]
            if len(assigned_refs) != len(set(assigned_refs)):
                raise ValueError('Assigned references overlap')
            if not set(assigned_refs) <= by_ref.keys():
                raise ValueError('Assigned reference absent from JLCPCB-populated BOM')
            lines += ['', '## Applied first-part selections', '',
                'Rows that had no catalogue part at all, so JLCPCB would not have populated them. These are first selections, not substitutions, and they remove no feeder fee; they make the part orderable and placed.', '',
                '| Instances | Designators | Part | Class | Why |',
                '| ---: | --- | --- | --- | --- |']
            for item in assigned:
                part = f"[{item['code']}](https://jlcpcb.com/partdetail/{item['code']}) / {item['mpn']}"
                lines.append('| ' + ' | '.join([str(item['instances']), esc(','.join(item['designators'])),
                    part, item.get('classification', '—'), esc(item['qualification'])]) + ' |')
        if candidates:
            chosen = [ref for c in candidates for ref in c.get('designators', [])]
            if len(chosen) != len(set(chosen)):
                raise ValueError('Candidate references overlap')
            if set(chosen) & ({ref for item in applied for ref in item['designators']}
                              | {ref for item in assigned for ref in item['designators']}):
                raise ValueError('Applied reference still listed as a candidate')
            if not set(chosen) <= by_ref.keys():
                raise ValueError('Candidate reference absent from JLCPCB-populated BOM')
            lines += ['', '## Basic optimization candidates', '',
                'Not applied to CAD, to the schematic or to the selected BOM. These target rows that still have no exact catalogue part selected. Check electrical requirements, footprint and quote/stock before approval. Keep all 0.1% resistors and high-power MIDI resistors out of ordinary 1%/0.1 W substitutions.', '',
                '| Target | Instances | Candidate / MPN | Class | Qualification |',
                '| --- | ---: | --- | --- | --- |']
            for candidate in candidates:
                lines.append('| ' + ' | '.join([esc(candidate['target']), str(candidate['instances']),
                    f"[{candidate['code']}]({candidate['source']}) / {candidate['mpn']}",
                    candidate['classification'], esc(candidate['qualification'])]) + ' |')
            opportunities = {}
            for ref in chosen:
                code = by_ref[ref].get('Supplier Part', '').strip().upper()
                state = cache.get(code, {}).get('status', 'Unassigned')
                opportunities[state] = opportunities.get(state, 0) + 1
            lines += ['', f"These candidates cover {len(chosen)} instances: " + ', '.join(f'{v} currently {k}' for k, v in opportunities.items()) + '. Counts assume all listed qualification conditions are satisfied.']
        if meta.get('review'):
            lines += ['', '## Requirement / substitution review', '', '| Parts / role | Decision | Reason |', '| --- | --- | --- |']
            for row in meta['review']:
                lines.append('| ' + ' | '.join(esc(row[k]) for k in ['parts', 'decision', 'reason']) + ' |')
        if meta.get('sources'):
            lines += ['', 'Requirements checked against: ' + ', '.join(f"[{x['title']}]({x['url']})" for x in meta['sources']) + '.']
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print('TOTALS', json.dumps(totals), 'groups', len(rows))


if __name__ == '__main__':
    main()
