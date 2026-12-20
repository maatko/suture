project('suture', 'c', 'java', version: '1.0', default_options : ['c_std=c11'])

includedir =  include_directories('include')

jni = dependency('jni', version: '>=1.8', modules: ['jvm'], required: true)

sources = files(
	'lib/suture.c', 'lib/hook.c',
	'lib/flag.c', 'lib/transform.c',
	'lib/stream.c', 'lib/disasm.c',
	'lib/asm.c', 'lib/code.c',
	'lib/tracker.c', 'lib/internal.h'
)

includes = files(
	'include/suture.h', 'include/suture/types.h',
	'include/suture/error.h', 'include/suture/hook.h',
	'include/suture/flag.h', 'include/suture/transform.h',
	'include/suture/stream.h', 'include/suture/opcodes.h',
	'include/suture/disasm.h', 'include/suture/tracker.h',
	'include/suture/asm.h', 'include/suture/code.h'
)

libsuture = static_library(
	'suture',
	sources + includes,
	dependencies: jni, 
	include_directories:includedir
)

suturedep = declare_dependency(
    link_with: libsuture,
    include_directories: includedir,
	dependencies: [jni]
)

meson.override_dependency('suture', suturedep)

if not meson.is_subproject()
	subdir('tests')
endif