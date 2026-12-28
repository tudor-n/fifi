#!/usr/bin/env python3
# Makes the ready-to-print Bambu A1 projects for the smooth shell (0.4 nozzle, textured plate, generic PLA) and slices them:
#   print_outer_shell_smooth_A1.3mf + print_shell_test_smooth_A1.3mf.   Usage: python3 make_shell_3mf.py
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
# support marker: the screen window's edge under the picture (a 75 mm bridge when printed upside down). Left alone, the slicer supports the
# screw holes and skips this edge. Box in the STL's coordinates: x0 x1 y0 y1 z0 z1 (STL x = -robot y, y = -robot x, z = 128 - robot z).
ENFORCER = {'print_outer_shell': (-37.5, 37.5, -77.5, -74.5, 80, 87)}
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
def slicer(what, *args):
    r = subprocess.run(['flatpak', 'run', '--command=bambu-studio', 'com.bambulab.BambuStudio', '--debug', '2', '--outputdir', WORK, *args],
                       capture_output=True, text=True)
    if r.returncode: sys.exit(f'{what}: slicer failed ({r.returncode})\n' + (r.stdout + r.stderr)[-3000:])
def main():
    os.makedirs(WORK, exist_ok=True)
    m = write('machine', 'Bambu Lab A1 0.4 nozzle', {}, 'Bambu Lab A1 0.4 nozzle')
    p = write('process', '0.12mm High Quality @BBL A1', PROCESS, 'fifi shell smooth 0.12 @BBL A1')
    f = write('filament', 'Generic PLA @BBL A1', FILAMENT, 'fifi cheap PLA smooth @BBL A1')
    for stl in ('print_outer_shell', 'print_shell_test'):
        shutil.copy(f'{HERE}/{stl}.stl', WORK)
        out = f'{stl}_smooth_A1.3mf'
        path = f'{WORK}/{out}'
        slicer(stl, '--curr-bed-type', 'Textured PEI Plate', '--load-settings', f'{m};{p}', '--load-filaments', f, '--orient', '0', '--arrange', '1',
               '--export-3mf', 'raw.3mf', f'{WORK}/{stl}.stl')
        if stl in ENFORCER: add_enforcer(f'{WORK}/raw.3mf', ENFORCER[stl])
        slicer(stl, '--slice', '0', '--export-3mf', out, f'{WORK}/raw.3mf')
        shutil.copy(path, HERE)
        used = json.loads(zipfile.ZipFile(path).read('Metadata/project_settings.config'))      # what the slicer really took
        for k, v in {**PROCESS, **FILAMENT}.items():
            if used.get(k) != v: print(f'  !! {k}: wanted {v}, slicer has {used.get(k)}')
        info = zipfile.ZipFile(path).read('Metadata/slice_info.config').decode()
        t = int(re.search(r'"prediction" value="(\d+)"', info)[1]); w = re.search(r'"weight" value="([\d.]+)"', info)[1]
        print(f'{out}: {t // 3600} h {t % 3600 // 60:02d} min, {w} g')
if __name__ == '__main__': main()
