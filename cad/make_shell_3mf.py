#!/usr/bin/env python3
# Makes the ready-to-print Bambu A1 projects for the smooth shell (0.4 nozzle, textured plate, generic PLA) and slices them:
#   print_outer_shell_smooth_A1.3mf + print_shell_test_smooth_A1.3mf.   Usage: python3 make_shell_3mf.py [test | shell | caps | masks | bumper] [0.12 | 0.16]   (caps = the 2 left-side caps, masks = the 3 sensor masks, bumper = the one under the nose: no supports, auto brim)
#   black [0.2 | 0.24 | 0.28] = bumper + 3 masks on one plate, FAST in PETG (print_black_parts_fast_PETG_A1.3mf), settings in FAST / FAST_FIL
#   redo = bumper only, PETG (print_bumper_cap_PETG_A1.3mf); chargecaps = 4 sizes of the charging cap (print_charge_caps_PETG_A1.3mf)
#   dock = the dock, PETG (print_dock_PETG_A1.3mf); arms = front caster arms, solid PETG (print_caster_arms_PETG_A1.3mf)
#   0.16 (owner's choice 29 Dec, ~3 h faster) goes to its own files: ..._smooth_0.16mm_A1.3mf
# The settings are Bambu's own "0.12mm High Quality @BBL A1" + "Generic PLA @BBL A1" with the changes in PROCESS / FILAMENT below.
import glob, json, os, re, shutil, subprocess, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
SYS = os.path.expanduser('~/.var/app/com.bambulab.BambuStudio/config/BambuStudio/system/BBL/')
WORK = os.path.expanduser('~/.cache/fifi_slice')                 # the flatpak can't see /tmp
PROCESS = {
    'layer_height': '0.12', 'wall_loops': '5', 'wall_generator': 'arachne',          # the 2 mm wall is solid: no infill shows through
    'wall_sequence': 'inner wall/outer wall',
    'outer_wall_speed': ['40'], 'inner_wall_speed': ['80'], 'small_perimeter_speed': ['100%'],   # slow and the same everywhere
    'overhang_1_4_speed': ['40'], 'overhang_2_4_speed': ['30'],
    'outer_wall_acceleration': ['1000'], 'inner_wall_acceleration': ['2000'], 'default_acceleration': ['3000'],  # no ringing round the holes
    'z_direction_outwall_speed_continuous': '1', 'sparse_infill_speed': ['100'], 'internal_solid_infill_speed': ['100'],
    'gap_infill_speed': ['60'], 'top_surface_speed': ['80'],
    'bottom_shell_layers': '20', 'top_shell_layers': '6', 'seam_position': 'back',
    'brim_type': 'no_brim', 'enable_prime_tower': '0', 'elefant_foot_compensation': '0.15',
    'enable_support': '1', 'support_type': 'tree(manual)', 'support_on_build_plate_only': '0',   # manual = only at the marker (ENFORCER)
    'support_interface_top_layers': '3', 'support_interface_spacing': '0.2', 'support_top_z_distance': '0.16',
}
FILAMENT = {
    'nozzle_temperature': ['210'], 'nozzle_temperature_initial_layer': ['215'], 'filament_max_volumetric_speed': ['8'],
    'textured_plate_temp': ['60'], 'textured_plate_temp_initial_layer': ['65'],
    'fan_min_speed': ['80'], 'fan_max_speed': ['80'],                                 # steady fan = steady gloss
    'slow_down_layer_time': ['10'], 'no_slow_down_for_cooling_on_outwalls': ['1'],
}
FAST = {   # black parts: standard Bambu speeds, solid walls
    'wall_loops': '4', 'wall_generator': 'arachne', 'enable_support': '0', 'enable_prime_tower': '0', 'brim_type': 'outer_only', 'brim_width': '8', 'brim_object_gap': '0', 'seam_position': 'back',
    'outer_wall_speed': ['120'], 'inner_wall_speed': ['150'],      # without brim and at 200 / 230 mm/s the bumper fell over (30 Dec)
}
FAST_FIL = {'filament_max_volumetric_speed': ['15'], 'slow_down_layer_time': ['8']}      # 15 = the owner's own "Generic PETG - Copy faster"
FAST_BASE = {'0.2': '0.20mm Standard @BBL A1', '0.24': '0.24mm Draft @BBL A1', '0.28': '0.28mm Extra Draft @BBL A1'}
# support marker: the screen window's edge under the picture (a 75 mm bridge when printed upside down). Left alone, the slicer supports the
# screw holes and skips this edge. Box in the STL's coordinates: x0 x1 y0 y1 z0 z1 (STL x = -robot y, y = -robot x, z = 128 - robot z).
ENFORCER = {'print_outer_shell': (-37.5, 37.5, -80.3, -77.3, 80, 87)}
idx = {}
for kind in ('machine', 'process', 'filament'):
    for f in glob.glob(SYS + kind + '/**/*.json', recursive=True):
        try: d = json.load(open(f))
        except ValueError: continue
        idx[kind, d.get('name')] = d
def flat(kind, name):
    d = idx[kind, name]; o = {}
    if d.get('inherits'): o = flat(kind, d['inherits'])
    for i in d.get('include') or []:
        if (kind, i) in idx: o.update({k: v for k, v in flat(kind, i).items() if k not in ('name', 'inherits')})
    o.update(d); return o
def write(kind, base, changes, name):
    d = flat(kind, base)
    d.update(changes); d['inherits'] = base if changes else ''; d['name'] = name; d['from'] = 'User' if changes else 'system'
    p = f'{WORK}/{kind}.json'; json.dump(d, open(p, 'w'), indent=1); return p
def add_enforcer(path, box):   # puts the marker into the project as a second part, "support_enforcer"
    z = zipfile.ZipFile(path); files = {n: z.read(n) for n in z.namelist()}; z.close()
    top = files['3D/3dmodel.model'].decode(); cfg = files['Metadata/model_settings.config'].decode()
    comp = re.search(r'<component [^>]*?/>', top)[0]; mesh = re.search(r'p:path="/([^"]+)"', comp)[1]
    off = [float(v) for v in re.search(r'transform="([^"]+)"', comp)[1].split()[9:]]
    b = [box[i] - off[i // 2] for i in range(6)]
    v = ''.join(f'<vertex x="{b[i]}" y="{b[2 + j]}" z="{b[4 + k]}"/>' for k in (0, 1) for j in (0, 1) for i in (0, 1))
    t = ''.join('<triangle v1="%d" v2="%d" v3="%d"/>' % q for q in [(0, 2, 1), (1, 2, 3), (4, 5, 6), (5, 7, 6), (0, 1, 4), (1, 5, 4),
                                                                     (2, 6, 3), (3, 6, 7), (0, 4, 2), (2, 4, 6), (1, 3, 5), (3, 7, 5)])
    obj = f'<object id="99" p:UUID="00010063-81cb-4c03-9d28-80fed5dfa1dc" type="model"><mesh><vertices>{v}</vertices><triangles>{t}</triangles></mesh></object>'
    files[mesh] = files[mesh].decode().replace('</resources>', obj + '</resources>').encode()
    new = re.sub(r'objectid="\d+"', 'objectid="99"', comp); new = re.sub(r'p:UUID="[^"]+"', 'p:UUID="00010063-b206-40ff-9872-83e8017abed1"', new)
    files['3D/3dmodel.model'] = top.replace(comp, comp + new).encode()
    part = re.search(r'<part .*?</part>', cfg, re.S)[0]
    mark = re.sub(r'<part [^>]*>', '<part id="99" subtype="support_enforcer">', part).replace('print_outer_shell.stl', 'support marker')
    mark = re.sub(r'\s*<metadata key="source_[^>]*/>', '', re.sub(r'face_count="\d+"', 'face_count="12"', mark))
    files['Metadata/model_settings.config'] = cfg.replace(part, part + mark).encode()
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, d in files.items(): z.writestr(n, d)
def mark_changed(path):        # lists our changed settings in the project; without the list the Bambu Studio WINDOW puts them all back to standard
    z = zipfile.ZipFile(path); files = {n: z.read(n) for n in z.namelist()}; z.close()
    n = 'Metadata/project_settings.config'; c = json.loads(files[n])
    c['different_settings_to_system'] = [';'.join(sorted(PROCESS)), ';'.join(sorted(FILAMENT)), '']
    files[n] = json.dumps(c, indent=4).encode()
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, d in files.items(): z.writestr(n, d)
def slicer(what, *args):
    r = subprocess.run(['flatpak', 'run', '--command=bambu-studio', 'com.bambulab.BambuStudio', '--debug', '2', '--outputdir', WORK, *args],
                       capture_output=True, text=True)
    for w in sorted(set(re.findall(r'found NON_CRITICAL slicing warnings: (.*)', r.stdout + r.stderr))): print(f'  !! {what}: {w}')   # e.g. floating regions (30 Dec)
    if r.returncode: sys.exit(f'{what}: slicer failed ({r.returncode})\n' + (r.stdout + r.stderr)[-3000:])
def black(lay='0.24', stl='print_black_parts', out='print_black_parts_fast_PETG_A1.3mf'):
    os.makedirs(WORK, exist_ok=True)
    for d, new in ((PROCESS, FAST), (FILAMENT, FAST_FIL)): d.clear(); d.update(new)
    build(stl, out, FAST_BASE[lay], 'Generic PETG @BBL A1', f'fifi black fast {lay} @BBL A1', 'fifi PETG fast @BBL A1')
def build(stl, out, pbase, fbase, pname, fname):
    m = write('machine', 'Bambu Lab A1 0.4 nozzle', {}, 'Bambu Lab A1 0.4 nozzle')
    p = write('process', pbase, PROCESS, pname); f = write('filament', fbase, FILAMENT, fname)
    shutil.copy(f'{HERE}/{stl}.stl', WORK); path = f'{WORK}/{out}'
    slicer(stl, '--curr-bed-type', 'Textured PEI Plate', '--load-settings', f'{m};{p}', '--load-filaments', f, '--orient', '0', '--arrange', '1',
           '--export-3mf', 'raw.3mf', f'{WORK}/{stl}.stl')
    slicer(stl, '--slice', '0', '--export-3mf', out, f'{WORK}/raw.3mf')
    mark_changed(path); shutil.copy(path, HERE)
    used = json.loads(zipfile.ZipFile(path).read('Metadata/project_settings.config'))
    for k, v in {**PROCESS, **FILAMENT}.items():
        if used.get(k) != v: print(f'  !! {k}: wanted {v}, slicer has {used.get(k)}')
    info = zipfile.ZipFile(path).read('Metadata/slice_info.config').decode()
    t = int(re.search(r'"prediction" value="(\d+)"', info)[1]); w = re.search(r'"weight" value="([\d.]+)"', info)[1]
    print(f'{out}: {t // 3600} h {t % 3600 // 60:02d} min, {w} g')
def main():
    if 'chargecaps' in sys.argv[1:]:      # 4 sizes; small + a tight fit: slower walls, lies flat, so no brim
        FAST.update({'brim_type': 'no_brim', 'outer_wall_speed': ['60'], 'inner_wall_speed': ['100']})
        return black('0.2', 'print_charge_caps', 'print_charge_caps_PETG_A1.3mf')
    if 'dock' in sys.argv[1:]:            # lies flat on its big top face: no brim
        FAST.update({'brim_type': 'no_brim', 'sparse_infill_density': '15%'})
        return black('0.24', 'print_dock', 'print_dock_PETG_A1.3mf')
    if 'arms' in sys.argv[1:]:            # front caster arms: solid, slower walls (the strips are springs), lies flat: no brim
        FAST.update({'brim_type': 'no_brim', 'sparse_infill_density': '100%', 'sparse_infill_pattern': 'zig-zag', 'outer_wall_speed': ['60'], 'inner_wall_speed': ['100']})
        return black('0.2', 'print_caster_arms', 'print_caster_arms_PETG_A1.3mf')
    if 'redo' in sys.argv[1:]: return black('0.24', 'print_bumper_cap', 'print_bumper_cap_PETG_A1.3mf')
    if 'black' in sys.argv[1:]: return black(*[a for a in sys.argv[1:] if a in FAST_BASE])
    lay = '0.16' if '0.16' in sys.argv[1:] else '0.12'; PROCESS['layer_height'] = lay
    what = [a for a in sys.argv[1:] if a in ('test', 'shell', 'caps', 'masks', 'bumper')]
    if what in (['caps'], ['masks'], ['bumper']): PROCESS.update(enable_support='0', brim_type='auto_brim')
    os.makedirs(WORK, exist_ok=True)
    m = write('machine', 'Bambu Lab A1 0.4 nozzle', {}, 'Bambu Lab A1 0.4 nozzle')
    p = write('process', f'{lay}mm High Quality @BBL A1', PROCESS, f'fifi shell smooth {lay} @BBL A1')
    f = write('filament', 'Generic PLA @BBL A1', FILAMENT, 'fifi cheap PLA smooth @BBL A1')
    for stl in {'test': ['print_shell_test'], 'shell': ['print_outer_shell'], 'caps': ['print_side_caps'], 'masks': ['print_tof_masks'], 'bumper': ['print_front_bumper']}.get(''.join(what), ['print_outer_shell', 'print_shell_test']):
        shutil.copy(f'{HERE}/{stl}.stl', WORK)
        out = f'{stl}_smooth_A1.3mf' if lay == '0.12' else f'{stl}_smooth_{lay}mm_A1.3mf'
        path = f'{WORK}/{out}'
        slicer(stl, '--curr-bed-type', 'Textured PEI Plate', '--load-settings', f'{m};{p}', '--load-filaments', f, '--orient', '0', '--arrange', '1',
               '--export-3mf', 'raw.3mf', f'{WORK}/{stl}.stl')
        if stl in ENFORCER: add_enforcer(f'{WORK}/raw.3mf', ENFORCER[stl])
        slicer(stl, '--slice', '0', '--export-3mf', out, f'{WORK}/raw.3mf')
        mark_changed(path)
        shutil.copy(path, HERE)
        used = json.loads(zipfile.ZipFile(path).read('Metadata/project_settings.config'))      # what the slicer really took
        for k, v in {**PROCESS, **FILAMENT}.items():
            if used.get(k) != v: print(f'  !! {k}: wanted {v}, slicer has {used.get(k)}')
        info = zipfile.ZipFile(path).read('Metadata/slice_info.config').decode()
        t = int(re.search(r'"prediction" value="(\d+)"', info)[1]); w = re.search(r'"weight" value="([\d.]+)"', info)[1]
        print(f'{out}: {t // 3600} h {t % 3600 // 60:02d} min, {w} g')
if __name__ == '__main__': main()
