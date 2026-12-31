# SPDX-License-Identifier: LGPL-2.1-or-later
# Optional dtk-sysprof tool tests (-Dsysprof-tool enabled/auto).

make_test_syscap = executable('make-test-syscap',
  'make-test-syscap.c',
  include_directories: inc,
  c_args: dtk_cargs,
  dependencies: dtk_deps + [sysprof_tool_dep],
  install: false)

test_tool_args = [dtk_sysprof, make_test_syscap]
if get_option('graphics') and sysprof_enabled
  test_tool_args += [dtk_perf]
endif
sysprof_tool_python = import('python').find_installation('python3')
test('sysprof-tool',
  sysprof_tool_python,
  args: [files('test-sysprof-tool.py')] + test_tool_args,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 180)
