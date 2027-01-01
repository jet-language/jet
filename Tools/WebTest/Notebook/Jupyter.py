"""Jupyter wire adapter for the production notebook protocol, plus nbconvert smoke test."""
import json
import os
import subprocess
import sys
from pathlib import Path


def launch(jet):
    from ipykernel.kernelapp import IPKernelApp
    from ipykernel.kernelbase import Kernel

    class JetKernel(Kernel):
        implementation = 'jet'
        implementation_version = '1'
        language_info = {'name': 'jet', 'mimetype': 'text/plain', 'file_extension': '.jet'}
        banner = 'Jet notebook'

        def command(self, line):
            child.stdin.write(json.dumps({'command': line}, ensure_ascii=False) + '\n')
            child.stdin.flush()
            reply = json.loads(child.stdout.readline())
            if reply['status'] != 'ok':
                raise ValueError(reply['body'])
            return reply['body']

        def do_execute(self, code, silent, store_history=True, user_expressions=None,
                       allow_stdin=False, **kwargs):
            count = self.execution_count
            try:
                self.command('add-jet ' + code)
                result = self.command('exec jupyter')
                if not result.startswith('status=ok;'):
                    raise ValueError(result.partition('; text=')[2])
                cell = json.loads(self.command('state'))['cells'][-1]
                output = cell['output']
                if not output or not output['live'] or output['quarantined']:
                    raise ValueError('No live Jet result')
                if not silent and output['text']:
                    self.send_response(self.iopub_socket, 'stream',
                                       {'name': 'stdout', 'text': output['text'] + '\n'})
            except (OSError, ValueError) as exc:
                error = {'ename': 'Jet', 'evalue': str(exc), 'traceback': [str(exc)]}
                if not silent:
                    self.send_response(self.iopub_socket, 'error', error)
                return dict(error, status='error', execution_count=count)
            return {'status': 'ok', 'execution_count': count, 'payload': [], 'user_expressions': {}}

    with subprocess.Popen([jet, 'notebook', '--protocol'], text=True, encoding='utf-8',
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as child:
        try:
            IPKernelApp.launch_instance(kernel_class=JetKernel, argv=sys.argv[3:])
        finally:
            child.stdin.close()


def smoke(jet):
    import nbformat

    # Leave the user's global kernelspec and notebook configuration untouched.
    root = Path.cwd() / 'jupyter-data'
    directory = root / 'kernels' / 'jet'
    directory.mkdir(parents=True, exist_ok=True)
    spec = {'argv': [sys.executable, str(Path(__file__).resolve()), 'kernel', jet,
                     '-f', '{connection_file}'], 'display_name': 'Jet', 'language': 'jet'}
    (directory / 'kernel.json').write_text(json.dumps(spec))
    cells = [nbformat.v4.new_code_cell(text) for text in
             ('x: 6', 'factor: 7\ny: x * factor', 'print(y)')]
    nbformat.write(nbformat.v4.new_notebook(cells=cells), 'three.ipynb')
    subprocess.run(['jupyter', 'nbconvert', '--execute', '--to', 'notebook',
                    '--ExecutePreprocessor.kernel_name=jet', '--output', 'result.ipynb',
                    'three.ipynb'], env=dict(os.environ, JUPYTER_PATH=str(root)), check=True)
    result = nbformat.read('result.ipynb', as_version=4)
    assert [cell.execution_count for cell in result.cells] == [1, 2, 3]
    assert result.cells[-1].outputs[-1].text.strip() == '42'
    print('PASS Jupyter three cells: 42')


if __name__ == '__main__':
    if sys.argv[1] == 'kernel':
        launch(sys.argv[2])
    else:
        smoke(sys.argv[1])
