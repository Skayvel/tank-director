# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import hashlib, os, subprocess
here=Path(__file__).resolve().parent
def h(b):return hashlib.sha256(b).hexdigest()
def compile(out,src,variant='',tests=False):
    env=dict(os.environ,TEMP=str(out),TMP=str(out),DOTNET_CLI_HOME=str(out),DOTNET_SKIP_FIRST_TIME_EXPERIENCE='1',
             DOTNET_CLI_TELEMETRY_OPTOUT='1',DOTNET_NOLOGO='1',DOTNET_MULTILEVEL_LOOKUP='0')
    dot=Path(os.environ['ProgramFiles'])/'dotnet'
    fw=Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework/v4.0.30319'
    refs='mscorlib System System.Core System.IO.Compression System.IO.Compression.FileSystem System.Drawing System.Windows.Forms System.Security System.Xml'.split()
    name='Trials.exe' if tests else 'TankRun255.exe'
    flags=[] if not variant else ['/define:'+variant]
    if tests:flags+=['/define:TRIAL','/main:TankRun.Trials','/target:exe']
    else:flags+=['/target:winexe']
    cmd=[dot/'dotnet.exe','exec',dot/'sdk/6.0.428/Roslyn/bincore/csc.dll','/nologo','/noconfig','/nostdlib',
        '/platform:x64','/langversion:9','/warnaserror+','/deterministic+','/optimize+','/debug-','/codepage:65001',
        '/utf8output','/out:'+name,'/resource:Payload.zip,Kit']+flags+['/reference:'+str(fw/(k+'.dll')) for k in refs]
    items=[here/'Safe.cs',out/'Kit.cs',here/'Room.cs',src/'SourceProof.cs',here/'Plugin.cs',here/'Mount.cs',here/'Program.cs',here/'EndStamp.cs',here/'Panel.cs']
    if tests:items+=[here/'Trials.cs']
    subprocess.run(cmd+items,cwd=out,env=env,check=True)
    print(name,h((out/name).read_bytes()),flush=True)
