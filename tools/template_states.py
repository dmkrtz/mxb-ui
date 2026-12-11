r"""template_states - editor pages for EVERY dialog of the game (a user must be able to build a 100 % complete theme
without the plugin having recorded each dialog in the game).

For every game dialog (themes/original/dialogs/*.html, generated from the game's .mnu files) that no recorded editor page shows:
  1. a recording of any test run that shows it (test/live/*-state.json) is taken as it is, or
  2. a state is built from the template: every <mx-*> element becomes a game item with the same fields a recording has (type, rect,
     sprites, colours, font, text offset, text from the template's comment), placed where the game shows it - on a recorded base page
     (an overlay dialog on top, a tab / sub page in place of its sibling).
Output: test/live/pass-original-zgen-<dialog>-0-state.json (removed and written again on every run) - tools/editor_states.py takes
them like recorded passes. Usage: python tools/template_states.py   (Build-Editor.ps1 runs it before editor_states.py)
"""
import glob, io, json, os, re, copy

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TPL = os.path.join(ROOT, 'web', 'themes', 'original', 'dialogs')
LIVE = os.path.join(ROOT, 'test', 'live')
SKIP = {'idd_splash', 'idd_intro', 'idd_background', 'idd_dummy', 'index'}   # system dialogs without a look of their own

def load(f):
    try: return json.load(open(f, encoding='utf-8-sig'))
    except Exception: return None

# ---- template -> items ------------------------------------------------------------------------------------------------------
def col(hexs, default=0):
    if not hexs: return default
    h = hexs.lstrip('#');
    if len(h) == 6: h += 'ff'
    r, g, b, a = (int(h[i:i + 2], 16) for i in (0, 2, 4, 6))
    return (a << 24) | (b << 16) | (g << 8) | r          # the game's colour (as recordings carry it)
def nums(s, n=2):
    v = [float(x) for x in (s or '').split()]; return (v + [0.0] * n)[:n]
ALIGN = {'left': 0, 'right': 1, 'center': 2}
def parse(name):
    p = os.path.join(TPL, name + '.html')
    if not os.path.exists(p): return None
    out = []
    for m in re.finditer(r'<mx-([a-z]+)((?:\s+[a-z0-9-]+="[^"]*")*)\s*>(?:</mx-[a-z]+>)?(?:\s*<!--\s*(.*?)\s*-->)?', open(p, encoding='utf-8').read()):
        tag, attrs, comment = m.group(1), dict(re.findall(r'([a-z0-9-]+)="([^"]*)"', m.group(2))), (m.group(3) or '')
        st = dict(re.findall(r'--([a-z]+):\s*([-\d.]+)', attrs.get('style', '')))
        if not {'x', 'y', 'w', 'h'} <= set(st): continue
        x, y, w, h = (float(st[k]) for k in 'xywh')
        out.append((tag, attrs, comment, x, y, w, h))
    return out
def rect(x, y, w, h): return [round(x / 1600, 5), round((x + w) / 1600, 5), round(y / 900, 5), round((y + h) / 900, 5)]
def textfields(a, it):
    it['fs'] = round(float(a.get('font-size', 20)) / 900, 5); it['align'] = ALIGN.get(a.get('align', 'left'), 0)
    tx, ty = nums(a.get('text-pos')); it['px'] = round(tx / 1600, 5); it['py'] = round(ty / 900, 5)
    it['font'] = (a.get('font', 'main') + '.fnt') if a.get('font') else 'main.fnt'
def tga(s): return (s + '.tga') if s else ''
def item(tag, a, comment, x, y, w, h):
    it = {'hidden': 0, 'disabled': 0, 'name': a.get('item', ''), 'rect': rect(x, y, w, h)}
    if tag == 'darkbox': it.update(type=12, color=col(a.get('color'), 0x7f000000))
    elif tag == 'bitmap': it.update(type=11, sprite=tga(a.get('sprite')))
    elif tag == 'text':
        it.update(type=10, text=comment, color=col(a.get('color'), 0xff000000), back=col(a.get('back'), 0)); textfields(a, it)
    elif tag == 'button':
        it.update(type=1, text=comment, on=0, s1=tga(a.get('sprite1')), s2=tga(a.get('sprite2')), s3=tga(a.get('sprite3')),
                  c1=col(a.get('color1'), 0xfff0f0f0), c2=col(a.get('color2'), 0xfff0f0f0), c3=col(a.get('color3'), 0xfff0f0f0)); textfields(a, it)
    elif tag == 'tab':
        it.update(type=2, text=comment, group=int(a.get('group', 0) or 0), active=0, s1=tga(a.get('sprite1')), s2=tga(a.get('sprite2')),
                  c1=col(a.get('color1'), 0xfff0f0f0), c2=col(a.get('color2'), 0xff000000)); textfields(a, it)
    elif tag in ('checkbox', 'radio'):
        bx, by = nums(a.get('box-pos')); bw, bh = nums(a.get('box-size'))
        it.update(type=5 if tag == 'checkbox' else 6, checked=0, text=comment, s1=tga(a.get('sprite1')), s2=tga(a.get('sprite2')),
                  spx=round(bx / 1600, 5), spy=round(by / 900, 5), ssx=round(bw / 1600, 5), ssy=round(bh / 900, 5), color=col(a.get('color'), 0xff3c3c3c))
        if tag == 'radio': it['group'] = int(a.get('group', 0) or 0)
        textfields(a, it)
    elif tag == 'edit':
        it.update(type=7, text='', password=0, focused=0, readonly=0, multiline=0, maxlen=99, c1=col(a.get('color1'), 0xff505050),
                  c2=col(a.get('color2'), 0xff000000), back=col(a.get('back'), 0xffdcdcdc)); textfields(a, it)
    elif tag == 'spin':
        bs = h / 1600 if True else 0; btn = round(h / 1600, 5)
        lay = a.get('arrows', 'left'); l1, l2 = (a.get('arrow-left') or 'arrow_lf1 arrow_lf2 arrow_lf3').split(), (a.get('arrow-right') or 'arrow_rg1 arrow_rg2 arrow_rg3').split()
        if lay == 'left': r1, r2 = rect(x, y, h, h), rect(x + h, y, h, h)
        else: r1, r2 = rect(x, y, h, h), rect(x + w - h, y, h, h)
        it.update(type=3, text=comment or '-', layout=0 if lay == 'left' else 1, btnSize=btn, color=col(a.get('color'), 0xff282828),
                  b1={'rect': r1, 'hover': 0, 'down': 0, 's1': tga(l1[0]), 's2': tga(l1[1 % len(l1)]), 's3': tga(l1[-1])},
                  b2={'rect': r2, 'hover': 0, 'down': 0, 's1': tga(l2[0]), 's2': tga(l2[1 % len(l2)]), 's3': tga(l2[-1])}); textfields(a, it)
    elif tag == 'slider':
        ks = float(a.get('knob-size', 20)); l1, l2 = (a.get('arrow-left') or 'slider_lf1 slider_lf2 slider_lf3').split(), (a.get('arrow-right') or 'slider_rg1 slider_rg2 slider_rg3').split()
        ends = a.get('arrows', 'ends') != 'none'; bw = h if ends else 0
        it.update(type=4, value=50, count=100, min=0.0, max=1.0, readonly=0, inactive=0, vertical=0, arrows=1 if ends else 0, knob=round(ks / 1600, 5), pos=0.5,
                  s1=tga(a.get('knob')), s2=tga(a.get('track')), track=rect(x + bw, y, w - 2 * bw, h))
        if ends:
            it['b1'] = {'rect': rect(x, y, bw, h), 'hover': 0, 'down': 0, 's1': tga(l1[0]), 's2': tga(l1[1 % len(l1)]), 's3': tga(l1[-1])}
            it['b2'] = {'rect': rect(x + w - bw, y, bw, h), 'hover': 0, 'down': 0, 's1': tga(l2[0]), 's2': tga(l2[1 % len(l2)]), 's3': tga(l2[-1])}
    elif tag in ('pull', 'dropdown'):
        op = a.get('opener', 'left'); ow = h
        box = rect(x + ow, y, w - ow, h) if op == 'left' else rect(x, y, w - ow, h); ar = rect(x, y, ow, h) if op == 'left' else rect(x + w - ow, y, ow, h)
        it.update(type=9, open=0, noSel=0, search=0, sel=0, visRows=int(a.get('rows', 10) or 10), color=col(a.get('color'), 0xff3c3c3c), back=col(a.get('back'), 0xffdcdcdc),
                  pullBack=col(a.get('drop-back'), 0xc8000000), pullC1=col(a.get('drop-color1'), 0xffffffff), pullC2=col(a.get('drop-color2'), 0xff283cf0),
                  box=box, arrowRect=ar, text=comment or '-', entries=[comment or '-']); textfields(a, it)
    elif tag == 'list':
        cw = [float(v) for v in (a.get('columns') or str(w)).split()]; heads = (a.get('headers') or '').split()
        rh = float(a.get('row-height', 20)); hh = float(a.get('head-height', 0)) if float(a.get('head-font-size', 0) or 0) > 0 else 0
        it.update(type=8, selectable=1, count=0, scroll=0, visRows=max(1, int((h - hh) / rh)), rowH=round(rh / 900, 5), sortbar=1 if hh else 0, sortbarH=round(hh / 900, 5),
                  sortCol=-1, sortDesc=0, c1=col(a.get('color1'), 0xff505050), c2=col(a.get('color2'), 0xff283cf0), c3=col(a.get('color3'), 0xff000000), back=col(a.get('back'), 0xffdcdcdc),
                  fit=0, fitRows=0, hc1=col(a.get('head-color1'), 0), hc2=col(a.get('head-color2'), 0), hc3=col(a.get('head-color3'), 0), hback=col(a.get('head-back'), 0),
                  sortFlag=0, sel=-1, cols=[{'w': round(c / 1600, 5), 'type': 0, 'head': heads[i] if i < len(heads) else ''} for i, c in enumerate(cw)], rows=[])
        textfields(a, it)
        it['hs'] = {'_': 0, 'fs': round(float(a.get('head-font-size', 0) or 0) / 900, 5), 'align': 0, 'px': round(nums(a.get('head-text-pos'))[0] / 1600, 5),
                    'py': round(nums(a.get('head-text-pos'))[1] / 900, 5), 'font': (a.get('head-font', 'main') + '.fnt') if hh else ''}
    else: return None
    return it
def dialog(name, h):
    els = parse(name)
    if not els: return None
    items = [i for i in (item(*e) for e in els) if i]
    return {'h': h, 'visible': 1, 'modal': 0, 'blocked': 0, 'name': name, 'items': items}

# ---- where each dialog sits: base recording + overlay (append) or in place of a sibling ---------------------------------------
BASE = {   # template .mnu -> a recorded page of that area (overlay dialogs go on top)
    'garage.mnu': 'mgar2-1', 'export.mnu': 'mgar2-1', 'multiclient.mnu': 'mpit-1', 'multijoin.mnu': 'cov4-0', 'connection.mnu': 'cov4-0',
    'options.mnu': 'acd-0', 'main.mnu': 'bb-1', 'profiles.mnu': 'chas59a-0', 'viewreplays.mnu': 'cov5b-0', 'replay.mnu': 'cov3-3',
    'test.mnu': 'cov2-10', 'testsetup.mnu': 'ce-1'}
INPLACE = {   # dialog -> (base recording, the sibling it replaces)
    'idd_garage_suspensions': ('mgar2-1', 'idd_garage_general'), 'idd_garage_general2': ('mgar2-1', 'idd_garage_general'),
    'idd_garage_drivetrain2': ('mgar2-1', 'idd_garage_general'), 'idd_garage_others2': ('mgar2-1', 'idd_garage_general'),
    'idd_race_info2': ('mpit-1', 'idd_race_info'),
    'idd_race_analysis': ('mpit-2', 'idd_race_practice'), 'idd_race_classification': ('mpit-2', 'idd_race_practice'),
    'idd_race_entries': ('mpit-2', 'idd_race_practice'), 'idd_race_ideallaptime': ('mpit-2', 'idd_race_practice'),
    'idd_race_penalties': ('mpit-2', 'idd_race_practice'), 'idd_race_startinggrid': ('mpit-2', 'idd_race_practice'),
    'idd_replay_holeshot': ('cov3-3', 'idd_replay_classification'), 'idd_bestbike': ('bl-0', 'idd_bestoverall'),
    'idd_poll_hud': ('acc-1', None)}
# own game modes: Straight Rhythm has a recording of its testing pit (cov6-5: page pit/straightrhythm_pit, frame
# idd_straightrhythm_testing_pit) - its other parts go in place of the shown part; the race frame idd_straightrhythm_pit in place of the
# testing frame. Testing Day has no recording: its page is built from its pit frame (page name assumed: pit/testingday_pit).
SR = 'cov6-5'
MODES = {
    'idd_straightrhythm_pit': (SR, ['idd_straightrhythm_testing_pit', 'idd_straightrhythm_eventinfo'], ['idd_straightrhythm_info']),
    'idd_straightrhythm_info': (SR, ['idd_straightrhythm_eventinfo'], []),
    'idd_straightrhythm_results': (SR, ['idd_straightrhythm_eventinfo'], []),
    'idd_straightrhythm_practiceclassification': (SR, ['idd_straightrhythm_eventinfo'], ['idd_straightrhythm_results']),
    'idd_straightrhythm_practiceruns': (SR, ['idd_straightrhythm_eventinfo'], ['idd_straightrhythm_results']),
    'idd_straightrhythm_raceruns': (SR, ['idd_straightrhythm_eventinfo'], ['idd_straightrhythm_results']),
    'idd_straightrhythm_races': (SR, ['idd_straightrhythm_eventinfo'], ['idd_straightrhythm_results']),
    'idd_testingday_pit': (None, [], []), 'idd_testingday_info': (None, [], ['idd_testingday_pit']),
    'idd_testingday_results': (None, [], ['idd_testingday_pit'])}

# buttons that open a generated dialog from its base page (test mode navigation); close buttons lead back to the base page
OPENERS = {'idd_setup_delete': 'id_delete', 'idd_serverinfo': 'ID_SERVERINFO', 'idd_garage_suspensions': 'id_suspensions_tab',
           'idd_garage_test': 'ID_TEST', 'idd_replay_name': 'id_save'}
CLOSERS = re.compile(r'^(id_ok|id_cancel|id_yes|id_no|id_back|id_done|id_close)$', re.I)

def main():
    for f in glob.glob(os.path.join(LIVE, 'pass-original-zgen-*-state.json')): os.remove(f)
    names = sorted(f[:-5] for f in os.listdir(TPL) if f.endswith('.html'))
    game = [n for n in names if not n.startswith('idd_mxbui') and not n.startswith('mx_') and n not in SKIP]
    states = {}
    for f in glob.glob(os.path.join(LIVE, '*-state.json')):
        if '-zgen-' in f: continue
        s = load(f)
        if s and s.get('active'): states[os.path.basename(f)[:-len('-state.json')]] = s
    # dialogs a page of the editor already shows (recorded passes + extra areas + modals): editor_states decides that - here: every
    # dialog that appears visible in a pass-original recording or an extra-areas state counts as shown
    extra = load(os.path.join(LIVE, 'extra-areas.json')) or {}
    used = set(k for k in states if k.startswith('pass-original-'))
    for k, v in extra.items():
        if k == '_modals': used |= {m['state'] for m in v}
        elif isinstance(v, dict):
            used |= set(v.get('states') or [])
            if v.get('rec'): used |= {'%s-%d' % (v['rec'], int(v.get('start', 0)) + i) for i in range(len(v.get('steps', [])) + 1)}
    shown = set()
    for k in used:
        s = states.get(k)
        if s: shown |= {d['name'].lower() for d in s['dialogs'] if d.get('visible')}
    made = 0; edges = {}
    for n in game:
        if n.lower() in shown: continue
        out = None
        rec = next((s for k, s in sorted(states.items()) if any(d['name'].lower() == n.lower() and d.get('visible') for d in s['dialogs'])), None)
        if rec: out = copy.deepcopy(rec); how = 'recording'
        else:
            dlg = dialog(n, 0x7f00c000 + made)
            if not dlg: continue
            how = 'template'
            if n in MODES:
                bk, drop, frames = MODES[n]
                if bk: out = copy.deepcopy(states.get(bk)); out['dialogs'] = [d for d in out['dialogs'] if d['name'] not in drop]
                else:
                    base = states.get('cov2-10') or {'dialogs': []}
                    out = {'active': 1, 'page': 'pit/testingday_pit', 'dialogs': [copy.deepcopy(d) for d in base['dialogs'] if d['name'] == 'idd_home']}
                for i, fn in enumerate(frames):
                    fd = dialog(fn, 0x7f00c800 + i)
                    if fd: out['dialogs'].append(fd)
                out['dialogs'].append(dlg)
            elif n in INPLACE:
                bk, sib = INPLACE[n]; out = copy.deepcopy(states.get(bk))
                if not out: continue
                if sib: out['dialogs'] = [d for d in out['dialogs'] if d['name'] != sib]
                out['dialogs'].append(dlg)
            else:
                mnu = re.search(r'original: (\S+\.mnu)', open(os.path.join(TPL, n + '.html'), encoding='utf-8').read())
                out = copy.deepcopy(states.get(BASE.get(mnu.group(1) if mnu else '', 'bb-1')))
                if not out: continue
                out['dialogs'].append(dlg)
        out['mxbGenerated'] = how
        # test mode: open it from its base page, close it back to that page (overlays and pages built on a recording)
        basekey = None
        if how == 'template':
            if n in INPLACE: basekey = INPLACE[n][0]
            elif n not in MODES:
                mnu = re.search(r'original: (\S+\.mnu)', open(os.path.join(TPL, n + '.html'), encoding='utf-8').read())
                basekey = BASE.get(mnu.group(1) if mnu else '', 'bb-1')
        me = 'pass-original-zgen-%s-0' % n.lower()
        if basekey and basekey in states:
            if n in OPENERS: edges['gen-open-' + n] = {'open': '', 'steps': [OPENERS[n]], 'states': [basekey, me]}
            for it in next(d for d in out['dialogs'] if d['name'] == n)['items']:
                if it.get('type') == 1 and CLOSERS.match(it.get('name', '')):
                    edges['gen-close-%s-%s' % (n, it['name'])] = {'open': '', 'steps': [it['name']], 'states': [me, basekey]}
        io.open(os.path.join(LIVE, 'pass-original-zgen-%s-0-state.json' % n.lower()), 'w', encoding='utf-8').write(json.dumps(out, ensure_ascii=False))
        made += 1
        print('  %-44s %s' % (n, how))
    io.open(os.path.join(LIVE, 'extra-areas-gen.json'), 'w', encoding='utf-8').write(json.dumps(edges, ensure_ascii=False, indent=1))
    print('template_states: %d dialog pages added, %d test mode clicks' % (made, len(edges)))

if __name__ == '__main__':
    main()
