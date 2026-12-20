javac = find_program('javac')

samples = ['Sample', 'Service']

classes = {}
foreach name : samples
	classes += {name: custom_target(
		name + '-class',
		input: 'samples/' + name + '.java',
		output: name + '.class',
		command: [javac, '-d', '@OUTDIR@', '@INPUT@']
	)}
endforeach

test_inc = include_directories('util')

testutil = static_library(
	'testutil',
	'util/util.c',
	include_directories: test_inc,
	dependencies: suturedep
)

test_stream = executable(
	'test_stream', 'src/test_stream.c',
	include_directories: test_inc,
	dependencies: suturedep
)
test('stream', test_stream)

test_transform = executable(
	'test_transform', 'src/test_transform.c',
	include_directories: test_inc,
	link_with: testutil,
	dependencies: suturedep
)
test('transform', test_transform, args: [classes['Sample']])

test_interface = executable(
	'test_interface', 'src/test_interface.c',
	include_directories: test_inc,
	link_with: testutil,
	dependencies: suturedep
)
test('interface', test_interface, args: [classes['Service']])

test_detour = executable(
	'test_detour', 'src/test_detour.c',
	include_directories: test_inc,
	link_with: testutil,
	dependencies: suturedep
)
test('detour', test_detour, args: [classes['Sample']])

test_code = executable(
	'test_code', 'src/test_code.c',
	include_directories: test_inc,
	link_with: testutil,
	dependencies: suturedep
)
test('code', test_code, args: [classes['Sample']])

test_malformed = executable(
	'test_malformed', 'src/test_malformed.c',
	include_directories: test_inc,
	dependencies: suturedep
)
test('malformed', test_malformed)

test_before = executable(
	'test_before', 'src/test_before.c',
	include_directories: test_inc,
	link_with: testutil,
	dependencies: suturedep
)
test('before', test_before, args: [classes['Sample']])
