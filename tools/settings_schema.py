"""Compile the shared layout to C++ metadata and a native Windows dialog template."""
import json
from pathlib import Path
import sys

schema = json.loads(Path(sys.argv[1]).read_text(encoding='utf-8'))
out = Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
def write(name, text):
    path = out / name
    if not path.exists() or path.read_text(encoding='utf-8') != text:
        path.write_text(text, encoding='utf-8')

def literal(s): return json.dumps(s, ensure_ascii=False)
records, options, controls = [], [], []
seen = set()
def field(f, kind, row):
    key = f['id']; en, ru = f['label']
    assert key not in seen and key.isidentifier(), key
    seen.add(key)
    records.append('{' + ','.join([literal(key), literal(kind), literal(en), literal(ru),
        str(row), str(f.get('platform') == 'windows').lower()]) + '}')
    for value, en, ru in f.get('options', []):
        options.append('{' + ','.join(map(literal, [key, value, en, ru])) + '}')

tabs = schema['tabs']
groups = {s['id']: s for s in schema['sections']}
order = [g for t in tabs for g in t['groups']]
assert sorted(order) == sorted(groups), 'Each section needs exactly one tab'
schema['sections'] = [groups[g] for g in order]
tab_for = {g: i for i,t in enumerate(tabs) for g in t['groups']}
visibility = []
footers = []
height, row = 0, 0
for section in schema['sections']:
    tab = tab_for[section['id']]
    if section['id'] == tabs[tab]['groups'][0]: y = 23
    visibility.append((tab, 'IDC_' + section['id']))
    first = y; block = []; field(section, 'group', row); y += 11
    for cells in section['rows']:
        row += 1
        for i, f in enumerate(cells):
            k, kind = f['id'], f['type']; field(f, kind, row)
            id = 'IDC_' + k
            visibility.append((tab,id))
            if kind == 'footer':
                footers.append(id)
                continue
            if kind in ('choice','edit','secret'): visibility.append((tab,id+'_LABEL'))
            if kind == 'choice':
                x = 45 if k == 'SERVER' else 90
                block += [f'LTEXT "", {id}_LABEL, 8,{y+2},{x-9},11', f'COMBOBOX {id},{x},{y},{204-x},100,CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP']
            elif kind == 'edit':
                block += [f'LTEXT "", {id}_LABEL, 8,{y},196,11', f'EDITTEXT {id},8,{y+12},196,72,ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP']
            elif kind == 'button':
                block.append(f'PUSHBUTTON "",{id},{8+100*i},{y},96,16')
            elif kind == 'secret':
                block += [f'LTEXT "", {id}_LABEL, 8,{y},196,11', f'EDITTEXT {id},8,{y+12},196,38,ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP']
            elif kind == 'toggle': block.append(f'AUTOCHECKBOX "",{id},8,{y},196,12')
            elif kind == 'value': block.append(f'LTEXT "",{id},8,{y},196,12,SS_NOPREFIX | SS_ENDELLIPSIS')
            else: raise ValueError(kind)
        y += {'choice':16,'edit':87,'secret':53,'button':18,'toggle':14,'value':14,'footer':0}[cells[0]['type']]
    y += 3
    controls += [f'GROUPBOX "",IDC_{section["id"]},3,{first},206,{y-first}', *block]; y += 3
    height = max(height, y+2)
controls.insert(0,'CONTROL "",IDC_TABS,"SysTabControl32",WS_TABSTOP,3,3,206,18')
if footers:
    controls.extend(f'PUSHBUTTON "",{cid},136,{height},68,16' for cid in footers)
    height += 21
write('settings_visibility.inc', '\n'.join(f'{{{t},{cid}}},' for t,cid in visibility))
write('settings_layout.rcinc', f'IDD_SETTINGS DIALOGEX 0,0,212,{height}\nSTYLE DS_SHELLFONT | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU\nEXSTYLE WS_EX_APPWINDOW\nCAPTION "QuotaBar"\nFONT 9,"Segoe UI"\nBEGIN\n' + '\n'.join(controls) + '\nEND\n')
en, ru = schema['title']
write('settings_schema.h', '#pragma once\n#include <string_view>\nnamespace schema {\nstruct Field { const char *key,*kind,*en,*ru; int row; bool windowsOnly; };\nstruct Option { const char *key,*value,*en,*ru; };\n' +
    f'inline constexpr const char *titleEn={literal(en)}, *titleRu={literal(ru)};\n' +
    'struct Tab { const char *id,*en,*ru; }; inline constexpr Tab tabs[]{'+','.join('{'+','.join(map(literal,[t['id'],*t['label']]))+'}' for t in tabs)+'};\n' +
    'inline constexpr int fieldTabs[]{'+','.join(str(tab_for[s['id']]) for s in schema['sections'] for _ in range(1+sum(map(len,s['rows']))))+'};\n' +
    'inline constexpr Field fields[]{'+',\n'.join(records)+'};\ninline constexpr Option options[]{'+',\n'.join(options)+'};\n}\n')
write('settings_bindings.inc', '\n'.join(f'{{"{f["id"]}", IDC_{f["id"]}{"_LABEL" if f.get("type") in ("choice","edit","secret") else ""}}},' for section in schema['sections'] for f in [section,*[f for cells in section['rows'] for f in cells]])+'\n')
root = Path(__file__).resolve().parents[1]
header = (root / 'vendor/picojson.h').read_text(encoding='utf-8')
notice = header.split('*/',1)[0].removeprefix('/*')
write('picojson-NOTICE.txt', 'picojson\n' + '\n'.join(line.removeprefix(' *').lstrip(' ') for line in notice.splitlines()).strip() + '\n')
resource = (root / 'preferences.rc').read_text(encoding='utf-8')
for relative in ('src/preferences_ids.h', 'assets/quotabar.ico', 'LICENSE'):
    resource = resource.replace(f'"{relative}"', f'"{(root / relative).as_posix()}"')
write('preferences.rc', resource)
