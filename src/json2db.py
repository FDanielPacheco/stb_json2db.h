# @file      json2db.py
# 
# @version   0.1.0
#
# @date      17-09-2026
#  
# @author    Fábio D. Pacheco, 
# @email     fabio.d.pacheco@inesctec.pt or pacheco.castro.fabio@gmail.com
# 
# @note
# sibdb 
# Copyright (C) 2026 Fábio D. Pacheco 
#
# Permission is hereby granted, free of charge, to any person obtaining a 
# copy of this software and associated documentation files (the “Software”), 
# to deal in the Software without restriction, including without limitation 
# the rights to use, copy, modify, merge, publish, distribute, sublicense, 
# and/or sell copies of the Software, and to permit persons to whom the 
# Software is furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included 
# in all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS 
# OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL 
# THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER 
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN 
# THE SOFTWARE.
#
import subprocess

class json2db:
        def __init__(self, path="/usr/local/bin/json2dbcli.exe"):
                self.path = path
        def _run(self, args):
                res = subprocess.run([self.path, *args], capture_output=True, text=True, check=False,)
                if res.returncode != 0:
                        raise RuntimeError(f"[json2dbcli][ERROR] {res.stderr.strip()}")
                return res.stdout
        def create(self):
                return self._run(["--create"])
        def add(self, tabname, timestamp, json_payload):
                return self._run(["--add", tabname, timestamp, json_payload])
        def clean(self, tabname):
                return self._run(["--clean", tabname])

