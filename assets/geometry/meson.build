geometry_files = [
  'proline.json',
  'standard_geometry.cif',
]

foreach asset : geometry_files
  asset_targets += [fs.copyfile(asset,
    install: true,
    install_dir: assets_dir / 'geometry')]
endforeach
