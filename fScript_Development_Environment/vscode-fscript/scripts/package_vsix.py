#!/usr/bin/env python3
"""Package the zero-dependency VS Code extension as an installable VSIX archive.

VSIX is an OPC zip containing a Visual Studio package manifest, the VS Code
package.json manifest, and extension assets. Designed for offline builds.
"""
from pathlib import Path
from xml.sax.saxutils import escape
import json
import zipfile
import sys

extension_root=Path(__file__).resolve().parents[1]
project_root=extension_root.parents[1]
pkg=json.loads((extension_root/'package.json').read_text())
output=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else project_root/(f"{pkg['name']}-{pkg['version']}.vsix")

manifest=f'''<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
  <Metadata>
    <Identity Language="en-US" Id="{escape(pkg['name'])}" Version="{escape(pkg['version'])}" Publisher="{escape(pkg['publisher'])}" />
    <DisplayName>{escape(pkg['displayName'])}</DisplayName>
    <Description xml:space="preserve">{escape(pkg['description'])}</Description>
    <Categories>Programming Languages,Linters</Categories>
    <Properties>
      <Property Id="Microsoft.VisualStudio.Code.Engine" Value="{escape(pkg['engines']['vscode'])}" />
    </Properties>
  </Metadata>
  <Installation>
    <InstallationTarget Id="Microsoft.VisualStudio.Code" />
  </Installation>
  <Dependencies />
  <Assets>
    <Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" />
    <Asset Type="Microsoft.VisualStudio.Services.Content.Details" Path="extension/README.md" />
    <Asset Type="Microsoft.VisualStudio.Services.Content.License" Path="extension/LICENSE" />
  </Assets>
</PackageManifest>
'''
ct='''<?xml version="1.0" encoding="utf-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="json" ContentType="application/json" />
  <Default Extension="js" ContentType="application/javascript" />
  <Default Extension="md" ContentType="text/markdown" />
  <Default Extension="py" ContentType="text/x-python" />
  <Default Extension="txt" ContentType="text/plain" />
  <Default Extension="vsixmanifest" ContentType="text/xml" />
  <Override PartName="/extension.vsixmanifest" ContentType="text/xml" />
</Types>
'''
source_files=[p for p in extension_root.rglob('*') if p.is_file() and not any(part in {'node_modules','.git','__pycache__'} for part in p.relative_to(extension_root).parts)]
output.parent.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(output,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as bundle:
 bundle.writestr('[Content_Types].xml',ct)
 bundle.writestr('extension.vsixmanifest',manifest)
 for p in sorted(source_files): bundle.write(p, 'extension/'+p.relative_to(extension_root).as_posix())
with zipfile.ZipFile(output) as bundle:
 assert bundle.testzip() is None
 assert 'extension/package.json' in bundle.namelist()
 assert json.loads(bundle.read('extension/package.json'))['main']=='./src/extension.js'
print('Created',output, f'({len(source_files)} source files)')
