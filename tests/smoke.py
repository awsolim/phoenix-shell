#!/usr/bin/env python3
"""Noninteractive smoke checks; interactive job-control needs a PTY."""
import pathlib, subprocess, tempfile
exe = pathlib.Path(__file__).resolve().parents[1] / "phoenixshell"
with tempfile.TemporaryDirectory() as td:
    d = pathlib.Path(td)
    script = f"pwd\ncd {td}\npwd\n/bin/echo hello\n/bin/echo content > output.txt\n/bin/cat < output.txt\n"
    p = subprocess.run([str(exe)], input=script, text=True, capture_output=True, timeout=10)
    assert p.returncode == 0, (p.stdout, p.stderr)
    assert td in p.stdout
    assert 'hello' in p.stdout
    assert (d / 'output.txt').read_text() == 'content\n'
    assert 'content' in p.stdout
    print('PASS: pwd, cd, external execution, input/output redirection, EOF')
