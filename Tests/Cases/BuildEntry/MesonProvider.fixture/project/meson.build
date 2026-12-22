project('jet-provider')
custom_target('result',
  input: 'input.txt', output: 'result.txt',
  command: [find_program('cp'), '@INPUT@', '@OUTPUT@'],
  build_by_default: true)
