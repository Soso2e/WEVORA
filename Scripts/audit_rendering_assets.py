"""Read-only UE 5.8 rendering asset audit (Nanite / VT / Texture Compression / Niagara / Maps).

Never modifies or saves assets. Writes Saved/Optimization/render-audit.json.
"""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(synchronous_search=True)
registry.wait_for_completion()

assets = registry.get_assets_by_path('/Game', recursive=True, include_only_on_disk_assets=True)

report = {
    'engine_version': unreal.SystemLibrary.get_engine_version(),
    'static_meshes': [],
    'textures': [],
    'niagara_systems': [],
    'materials': [],
    'maps': {},
    'errors': [],
}

for data in assets:
    class_name = str(data.asset_class_path.asset_name)
    pkg = str(data.package_name)
    if class_name == 'StaticMesh':
        try:
            mesh = data.get_asset()
            if mesh is None:
                continue
            nanite_settings = mesh.get_editor_property('nanite_settings')
            nanite_enabled = bool(nanite_settings.get_editor_property('enabled')) if nanite_settings else False
            num_lods = int(mesh.get_num_lods())
            report['static_meshes'].append({
                'asset': pkg,
                'nanite_enabled': nanite_enabled,
                'num_lods': num_lods,
            })
        except Exception as e:
            report['errors'].append(f'StaticMesh {pkg}: {e}')
    elif class_name == 'Texture2D':
        try:
            tex = data.get_asset()
            if tex is None:
                continue
            vt = bool(tex.get_editor_property('virtual_texture_streaming'))
            comp = str(tex.get_editor_property('compression_settings'))
            sx = int(tex.blueprint_get_size_x())
            sy = int(tex.blueprint_get_size_y())
            mip_gen = str(tex.get_editor_property('mip_gen_settings'))
            tex_group = str(tex.get_editor_property('lod_group'))
            report['textures'].append({
                'asset': pkg,
                'size': [sx, sy],
                'virtual_texture_streaming': vt,
                'compression_settings': comp,
                'lod_group': tex_group,
                'mip_gen_settings': mip_gen,
            })
        except Exception as e:
            report['errors'].append(f'Texture2D {pkg}: {e}')
    elif class_name == 'NiagaraSystem':
        try:
            ns = data.get_asset()
            report['niagara_systems'].append({
                'asset': pkg,
                'loaded': ns is not None,
            })
        except Exception as e:
            report['errors'].append(f'NiagaraSystem {pkg}: {e}')
    elif class_name == 'Material':
        if pkg.startswith('/Game/WEVORA'):
            try:
                mat = data.get_asset()
                if mat is None:
                    continue
                blend = str(mat.get_editor_property('blend_mode'))
                shading = str(mat.get_editor_property('shading_model'))
                two_sided = bool(mat.get_editor_property('two_sided'))
                report['materials'].append({
                    'asset': pkg,
                    'blend_mode': blend,
                    'shading_model': shading,
                    'two_sided': two_sided,
                })
            except Exception as e:
                report['errors'].append(f'Material {pkg}: {e}')

level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

for map_path in (
    '/Game/WEVORA/Maps/L_CombatPlayground',
    '/Game/WEVORA/Maps/L_SoloArenaPrototype',
    '/Game/ThirdPerson/Lvl_ThirdPerson',
):
    try:
        ok = level_sub.load_level(map_path)
        if not ok:
            report['maps'][map_path] = {'loaded': False}
            continue
        actors = actor_sub.get_all_level_actors()
        counts = {}
        lights = []
        fog_actors = []
        pp_actors = []
        for a in actors:
            cn = a.get_class().get_name()
            counts[cn] = counts.get(cn, 0) + 1
            if 'Light' in cn:
                lights.append({'name': a.get_name(), 'class': cn})
            if 'Fog' in cn:
                fog_actors.append({'name': a.get_name(), 'class': cn})
            if 'PostProcess' in cn:
                pp_actors.append({'name': a.get_name(), 'class': cn})
        report['maps'][map_path] = {
            'loaded': True,
            'actor_count': len(actors),
            'class_counts': dict(sorted(counts.items())),
            'lights': lights,
            'fog_actors': fog_actors,
            'post_process_actors': pp_actors,
        }
    except Exception as e:
        report['errors'].append(f'Map {map_path}: {e}')

# Summary stats
meshes = report['static_meshes']
texs = report['textures']
report['summary'] = {
    'total_static_meshes': len(meshes),
    'nanite_enabled_meshes': sum(1 for m in meshes if m['nanite_enabled']),
    'nanite_disabled_meshes': sum(1 for m in meshes if not m['nanite_enabled']),
    'total_textures': len(texs),
    'vt_enabled_textures': sum(1 for t in texs if t['virtual_texture_streaming']),
    'vt_disabled_textures': sum(1 for t in texs if not t['virtual_texture_streaming']),
    'texture_compression_counts': {},
    'total_niagara_systems': len(report['niagara_systems']),
}
comp_counts = {}
for t in texs:
    c = t['compression_settings']
    comp_counts[c] = comp_counts.get(c, 0) + 1
report['summary']['texture_compression_counts'] = dict(sorted(comp_counts.items()))

out = ROOT / 'Saved/Optimization/render-audit.json'
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
unreal.log('WEVORA_RENDER_AUDIT ' + str(out))
