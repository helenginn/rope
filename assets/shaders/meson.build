# Shaders shared by both platforms
shaders_files = [
  'axes.fsh',
  'axes.vsh',
  'box.fsh',
  'box.vsh',
  'color_only.fsh',
  'density.fsh',
  'density.vsh',
  'floating_box.vsh',
  'lemon.fsh',
  'lemon.vsh',
  'lighting.fsh',
  'multiply.fsh',
  'pencil_shading.fsh',
  'point.fsh',
  'point.vsh',
  'progress.fsh',
  'quad.fsh',
  'quad.vsh',
  'reflections.fsh',
  'scrollbox.fsh',
  'shade.fsh',
  'simple_point.fsh',
  'simple_point.vsh',
  'unproj_axes.vsh',
  'untangle_axes.fsh',
  'untangle_axes.vsh',
  'with_matrix.vsh',
]

if is_native
  shader_source = '../shaders_desktop'

  # Desktop-only shaders
  shaders_files += [
    'floating_box.fsh',
    'indexed_box.fsh',
    'torque.fsh',
    'torque.vsh',
  ]
else
  shader_source = '../shaders_webgl'
endif

foreach asset : shaders_files
  asset_targets += [fs.copyfile(shader_source / asset, asset,
    install: true,
    install_dir: assets_dir / 'shaders')]
endforeach
