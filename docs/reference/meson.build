toml_conf = configuration_data()
toml_conf.set('version', meson.project_version())

gidocgen = find_program('gi-docgen', required: get_option('documentation'), native: true)

compress_docs = get_option('compress-docs')

if compress_docs and gidocgen.found() and gidocgen.version().version_compare('< 2026.2')
  warning('gi-docgen >= 2026.2 is required for -Dcompress-docs. Disabling compression.')
  compress_docs = false
endif

if compress_docs
  toml_conf.set('compress_section', '[compress]\nenabled = true')
else
  toml_conf.set('compress_section', '')
endif

gidocgen_common_args = [
  '--quiet',
  '--no-namespace-dir',
]

if get_option('werror')
  gidocgen_common_args += ['--fatal-warnings']
endif

docs_dir = gtk_datadir / 'doc'

if get_option('documentation') and not build_gir
  error('API reference requires introspection.')
endif

subdir('gdk')
subdir('gsk')
subdir('gtk')
