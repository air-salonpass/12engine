"""Visual Studioの項目を実フォルダー別Filterへ整理する--checkで登録漏れを検査する"""
from pathlib import Path, PureWindowsPath
import argparse,xml.etree.ElementTree as ET,uuid,re
NS='http://schemas.microsoft.com/developer/msbuild/2003';ET.register_namespace('',NS)
T=lambda x:'{'+NS+'}'+x
KINDS={'ClCompile','ClInclude','None','FxCompile','ResourceCompile','Image','Text'}
def grouping(name):
 p=PureWindowsPath(name);parts=list(p.parts[:-1]);parts=[x for x in parts if x not in ('.','..')]
 if not parts and p.suffix.lower() in ('.md','.txt'):return 'Documentation'
 if not parts:return 'Shaders' if p.suffix.lower() in ('.hlsl','.hlsli','.cso','.cod') else 'Application'
 if parts[0].lower()=='imgui':parts=['ThirdParty','ImGui']+parts[1:]
 return '\\'.join(parts)
def items(tree):
 return [(e.tag.split('}')[-1],e.attrib['Include']) for g in tree.findall(T('ItemGroup')) for e in g if e.tag.split('}')[-1] in KINDS and 'Include' in e.attrib]
def sync(project,check):
 tree=ET.parse(project);existing=items(tree.getroot());keys={x[1].lower() for x in existing};missing=[]
 # Headerと説明は自動登録するcppはコンパイル対象が変わるため自動で追加しない
 if project.parent.name=='Rendering' and project.stem in ('3dgp','CustomizeFighter'):
  for folder in ['Editor','Scripting','Terrain','Documentation','Application','Scripts','Components','Debug','Effects']:
   for file in (project.parent/folder).rglob('*'):
    if file.is_file() and file.suffix.lower() in ('.h','.hpp','.md','.hlsli'):
     name=str(file.relative_to(project.parent)).replace('/','\\')
     if name.lower() not in keys:missing.append(('ClInclude' if file.suffix.lower() in ('.h','.hpp') else 'None',name));keys.add(name.lower())
 if project.parent.name=='Rendering' and project.stem in ('3dgp','CustomizeFighter'):
  for name in ['..\\AGENTS.md','..\\Tools\\SyncProjectFilters.py','..\\Tools\\SyncProjectFilters.ps1','imgui\\DOCKING_VERSION.md','imgui\\LICENSE.txt']:
   if (project.parent/Path(name.replace('\\','/'))).exists() and name.lower() not in keys:missing.append(('None',name));keys.add(name.lower())
 if missing and not check:
  # Projectの既存プロパティ 条件 ビルド設定は書き直さず末尾へ追加する
  s=project.read_text(encoding='utf-8-sig');extra='\n  <ItemGroup>\n'+''.join('    <'+k+' Include="'+n+'" />\n' for k,n in missing)+'  </ItemGroup>\n'
  project.write_text(s.replace('</Project>',extra+'</Project>'),encoding='utf-8-sig');existing+=missing
 target=Path(str(project)+'.filters');old=ET.parse(target).getroot() if target.exists() else ET.Element(T('Project'))
 olditems=items(old);mapped={(e.tag.split('}')[-1],e.attrib.get('Include','')):e.findtext(T('Filter')) for g in old.findall(T('ItemGroup')) for e in g}
 problems=[n for k,n in existing if (k,n) not in olditems or not mapped.get((k,n))]+[n for k,n in missing]
 if check:
  if problems:print(str(project)+': 未整理 '+str(len(problems)));return False
  print(str(project)+': OK ('+str(len(existing))+'項目)');return True
 root=ET.Element(T('Project'),{'ToolsVersion':'4.0'});groups=ET.SubElement(root,T('ItemGroup'));filters=set()
 for k,n in existing:
  folder=grouping(n);parts=folder.split('\\')
  for i in range(1,len(parts)+1):filters.add('\\'.join(parts[:i]))
 for f in sorted(filters):
  e=ET.SubElement(groups,T('Filter'),{'Include':f});ET.SubElement(e,T('UniqueIdentifier')).text='{'+str(uuid.uuid5(uuid.NAMESPACE_URL,'engine-filter/'+f)).upper()+'}'
 entries=ET.SubElement(root,T('ItemGroup'));seen=set()
 for k,n in existing:
  if (k,n) in seen:continue
  seen.add((k,n));e=ET.SubElement(entries,T(k),{'Include':n});ET.SubElement(e,T('Filter')).text=grouping(n)
 ET.indent(root,space='  ');ET.ElementTree(root).write(target,encoding='utf-8',xml_declaration=True)
 print(str(project)+': 整理 '+str(len(seen))+'項目');return True
if __name__=='__main__':
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check',action='store_true');args=parser.parse_args()
 root=Path(__file__).resolve().parent.parent;projects=list((root/'Rendering').glob('*.vcxproj'))+list((root/'Tools').rglob('*.vcxproj'))
 ok=True
 for project in projects:ok=sync(project,args.check) and ok
 raise SystemExit(0 if ok else 1)
