# SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only Setup adapter. Encode failures for Windows PowerShell independent of code page."""
from pathlib import Path
import sys,base64
sys.path.insert(0,str(Path(__file__).resolve().parent))
import TankRun as app
if __name__=='__main__':
    try:
        app.require(sys.version_info>=(3,11),'需要 Python 3.11+')
        files,lab=app.bundle()
        app.require(not lab,'仅正式专服')
        print(app.preflight(Path(sys.argv[1]),files,sys.argv[2]=='True',stock=True))
    except (ValueError,OSError,KeyError) as e:
        print('ERR64 '+base64.b64encode(str(e).encode('utf8')).decode('ascii'))
        sys.exit(1)
