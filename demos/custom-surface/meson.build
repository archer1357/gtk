# demos/custom-surface

if not wayland_enabled
  subdir_done()
endif

wlmod = import('unstable-wayland')

layer_shell_proto = wlmod.scan_xml(
  'wlr-layer-shell-unstable-v1.xml',
)

xdg_shell_proto = wlmod.scan_xml(
  wlmod.find_protocol(
    'xdg-shell',
    state : 'stable',
  ),
)

custom_surface_sources = files(
  'custom-surface.c',
  'custom-layer-surface.c',
) + xdg_shell_proto + layer_shell_proto


executable('gtk4-custom-surface',
  sources: custom_surface_sources,
  c_args: common_cflags + '-DG_LOG_DOMAIN="custom-surface"',
  dependencies: [ libgtk_dep, gmodule_headers_dep ],
  include_directories: confinc,
  link_args: extra_demo_ldflags,
  install: false,
)
