geometry_files = [
  'proline.json',
  'standard_geometry.cif',
]

foreach asset : geometry_files
  fs.copyfile(asset,
    install: true,
    install_dir: assets_dir / 'geometry')
endforeach
