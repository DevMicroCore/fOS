'use strict';

const vscode = require('vscode');
const fs = require('fs');
const path = require('path');
const { execFile, spawn } = require('child_process');
const catalog = require('./catalog.json');

const nativeByName = new Map(catalog.natives.map(item => [item.name.toLowerCase(), item]));
const methodByName = new Map(catalog.methods.map(item => [item.name, item]));
const propertyHelp = {
  text: 'Text shown by a label/button or text-input control (supported widgets only).',
  value: 'Current value of a compatible control (slider, roller, dropdown, etc.).',
  checked: 'Boolean checked state for switch/checkbox.',
  hidden: 'Show or hide a named UI widget.',
  enabled: 'Enable or disable a named UI widget.',
  pressed: 'Current pressed state (read-only).'
};
const uiKeyHelp = {
  type: 'Widget type; supported values are derived from fosc UiSymbols.',
  id: 'Unique object ID used in fScript expressions and events.',
  parent: 'ID of a preceding parent UI object.',
  x: 'Horizontal position. Pixels, e.g. 20, or % of parent width, e.g. 15%.',
  y: 'Vertical position. Pixels or % of parent height.',
  w: 'Width in pixels or % of parent width.',
  h: 'Height in pixels or % of parent height.',
  font: 'Font size in pixels (20, 24, 40).',
  bg: 'Background: 0xRRGGBB or theme.',
  fg: 'Text/foreground color: 0xRRGGBB.',
  target: 'Target textarea ID used by a keyboard.',
  tab_height: 'Tab header height in pixels or % of tabview height.',
  rows: 'Number of visible rows in a roller.',
  text: 'Initial widget text. The first = is treated as the key/value divider.',
  native_style: 'Use a native widget style (true/false).',
};
const eventTypes = {
  click: null,
  changed: ['textarea', 'switch', 'checkbox', 'roller', 'dropdown', 'slider', 'tabview'],
  value_changed: ['textarea', 'switch', 'checkbox', 'roller', 'dropdown', 'slider', 'tabview'],
  pressed: ['button', 'switch', 'checkbox', 'slider'],
  released: ['button', 'switch', 'checkbox', 'slider'],
  ready: ['keyboard'], cancel: ['keyboard'],
  pointer_down: ['canvas', 'panel'], pointer_move: ['canvas', 'panel'], pointer_up: ['canvas', 'panel']
};
const systemMembers = { 'Serial': 'printf', 'timer': 'start', 'system': 'restart' };
const knownProperties = new Map([
  ['text', ['label','button','textarea','checkbox','roller','dropdown']],
  ['value', ['textarea','switch','checkbox','roller','dropdown','slider','tabview']],
  ['checked', ['switch','checkbox']],
  ['hidden', catalog.types], ['enabled', catalog.types], ['pressed', catalog.types]
]);

function config() { return vscode.workspace.getConfiguration('fscript'); }
function exists(file) { try { return fs.statSync(file).isFile(); } catch (_) { return false; } }
function layoutFor(source) {
  const folder = path.dirname(source);
  const preferred = path.join(folder, config().get('layoutFilename', 'layout.ui'));
  if (exists(preferred)) return preferred;
  for (const other of ['layout.ui', 'main.ui']) {
    const candidate = path.join(folder, other);
    if (exists(candidate)) return candidate;
  }
  return null;
}
function sourceFor(document) {
  if (document.languageId === 'fscript') return document.uri.fsPath;
  if (document.languageId === 'fscript-ui') {
    const src = path.join(path.dirname(document.uri.fsPath), 'main.fscript');
    return exists(src) ? src : null;
  }
  return null;
}
function parseLayout(text) {
  const objects = new Map();
  for (const [index, line] of text.split(/\r?\n/).entries()) {
    if (!line.trim() || /^\s*#/.test(line)) continue;
    const values = {};
    for (const field of line.split(';')) {
      const at = field.indexOf('=');
      if (at > 0) values[field.slice(0, at).trim().toLowerCase()] = field.slice(at + 1).trim();
    }
    if (catalog.types.includes((values.type || '').toLowerCase()) && /^[A-Za-z_]\w*$/.test(values.id || '')) {
      objects.set(values.id, { type: values.type.toLowerCase(), line: index, parent: values.parent || '' });
    }
  }
  return objects;
}
function objectsFor(document) {
  const filename = document.languageId === 'fscript-ui' ? document.uri.fsPath : layoutFor(document.uri.fsPath);
  if (!filename) return new Map();
  if (document.languageId === 'fscript-ui') return parseLayout(document.getText());
  try { return parseLayout(fs.readFileSync(filename, 'utf8')); } catch (_) { return new Map(); }
}
function userSymbols(document) {
  const result = new Map();
  const text = document.getText();
  for (const match of text.matchAll(/\bfunction\s+([A-Za-z_]\w*)\s*\(([^)]*)\)/g)) {
    const params = match[2].trim() ? match[2].split(',').map(v => v.trim()) : [];
    result.set(match[1], {name:match[1], params, description:'User-defined function'});
  }
  const vars = [...text.matchAll(/\bvar\s+([A-Za-z_]\w*)\b/g)].map(match => match[1]);
  return {functions:result, variables:[...new Set(vars)]};
}
function makeSnippet(name, params) {
  const args = params.map((p, i) => '${' + (i + 1) + ':' + p + '}').join(', ');
  return new vscode.SnippetString(name + '(' + args + ')');
}
function completion(label, kind, insertText, description, detail) {
  const item = new vscode.CompletionItem(label, kind);
  item.insertText = insertText || label;
  if (description) item.documentation = new vscode.MarkdownString(description);
  if (detail) item.detail = detail;
  return item;
}
function eventCompletion(event) {
  return completion(event, vscode.CompletionItemKind.Event, event,
    'fOS event handler: `on object.' + event + '` followed by a block and `end`.');
}
function memberCompletions(object, objects, eventContext) {
  if (object === 'app') return eventContext ? catalog.systemEvents.map(eventCompletion) : [];
  if (systemMembers[object] && !eventContext) {
    const builtin = nativeByName.get((object + '.' + systemMembers[object]).toLowerCase());
    return builtin ? [completion(systemMembers[object], vscode.CompletionItemKind.Function,
      makeSnippet(systemMembers[object],builtin.params), builtin.description, builtin.name + '(' + builtin.params.join(', ') + ')')] : [];
  }
  const entry = objects.get(object);
  if (!entry) return [];
  if (eventContext) return catalog.events.filter(name => !eventTypes[name] || eventTypes[name].includes(entry.type)).map(eventCompletion);
  const results = [];
  for (const name of catalog.properties) {
    if (knownProperties.get(name)?.includes(entry.type)) {
      results.push(completion(name, vscode.CompletionItemKind.Property, name, propertyHelp[name], entry.type + ' property'));
    }
  }
  for (const method of catalog.methods) {
    if (!method.types.includes(entry.type)) continue;
    const signature = method.name + '(' + method.params.join(', ') + ')';
    results.push(completion(method.name, vscode.CompletionItemKind.Method,
      makeSnippet(method.name, method.params), 'UI method for `'+entry.type+'`.', signature));
  }
  return results;
}
function uiCompletions(document, position) {
  const prefix = document.lineAt(position.line).text.slice(0, position.character);
  if (/^\s*#/.test(prefix)) return [];
  const equals = /(?:^|;)\s*([A-Za-z_]\w*)\s*=\s*([^;]*)$/.exec(prefix);
  if (equals) {
    const key = equals[1].toLowerCase();
    const val = equals[2];
    let choices = [];
    if (key === 'type') choices = catalog.types;
    else if (key === 'parent') choices = [...objectsFor(document).keys()];
    else if (key === 'target') choices = [...objectsFor(document)].filter(([, o]) => o.type === 'textarea').map(([id]) => id);
    else if (['hidden', 'enabled', 'scrollable', 'clickable', 'native_style', 'styleless', 'one_line', 'checked'].includes(key)) choices = ['true','false'];
    else if (key === 'align') choices = ['left','center','right'];
    else if (key === 'bg') choices = ['theme', '0x000000', '0xFFFFFF'];
    else if (key === 'fg') choices = ['0xFFFFFF', '0x000000'];
    else if (['x','y','w','h','tab_height'].includes(key)) choices = ['0%', '10%', '25%', '50%', '100%'];
    return choices.filter(v => v.startsWith(val) || !val).map(v => completion(v,vscode.CompletionItemKind.Value,v, uiKeyHelp[key]));
  }
  return catalog.uiFields.map(key => completion(key, vscode.CompletionItemKind.Property, key + '=', uiKeyHelp[key] || 'fOS UI layout field.'));
}
function scriptCompletions(document, position) {
  const prefix = document.lineAt(position.line).text.slice(0, position.character);
  if (/^\s*(?:--|\/\/)/.test(prefix)) return [];
  const member = /(?:^|[^A-Za-z0-9_])([A-Za-z_]\w*)\.([A-Za-z_]\w*)?$/.exec(prefix);
  const objects = objectsFor(document);
  if (member) {
    const eventContext = /^\s*on\s+\w+\.[A-Za-z_]*$/.test(prefix);
    return memberCompletions(member[1], objects, eventContext);
  }
  const eventStart = /^\s*on\s+[A-Za-z_]*$/.test(prefix);
  if (eventStart) {
    return ['app', ...objects.keys()].map(name => completion(name, vscode.CompletionItemKind.Event, name + '.',
      name === 'app' ? 'System events: start, close, theme_changed, timer.' : `Events for ${objects.get(name).type} widget.`));
  }
  const result = [];
  for (const native of catalog.natives) {
    if (native.name.includes('.')) continue; // dotted native functions have member completions
    result.push(completion(native.name, vscode.CompletionItemKind.Function, makeSnippet(native.name,native.params),
      native.description, native.name + '(' + native.params.join(', ') + ')'));
  }
  for (const kw of catalog.keywords) result.push(completion(kw, vscode.CompletionItemKind.Keyword,kw,'fScript keyword'));
  for (const special of Object.keys(systemMembers)) result.push(completion(special,vscode.CompletionItemKind.Module,special + '.', 'fScript system API namespace'));
  for (const [id, object] of objects) result.push(completion(id,vscode.CompletionItemKind.Variable,id,`${object.type} in layout.ui`));
  const symbols = userSymbols(document);
  for (const fn of symbols.functions.values()) result.push(completion(fn.name,vscode.CompletionItemKind.Function,makeSnippet(fn.name,fn.params),fn.description,fn.name + '(' + fn.params.join(', ') + ')'));
  for (const name of symbols.variables) result.push(completion(name,vscode.CompletionItemKind.Variable,name,'Declared fScript variable'));
  return result;
}
function calledFunction(document, position) {
  const before = document.getText(new vscode.Range(new vscode.Position(0,0),position));
  const open = before.lastIndexOf('(');
  if (open < 0) return null;
  const matched = /([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)?)\s*$/.exec(before.slice(0,open));
  if (!matched) return null;
  const name = matched[1];
  const suffix = before.slice(open+1);
  // Approximate argument index (does not parse nested expressions/quoted commas).
  const activeParameter = Math.max(0, (suffix.match(/,/g)||[]).length);
  let fn = nativeByName.get(name.toLowerCase());
  if (!fn && name.includes('.')) {
    const [uiId, methodName] = name.split('.');
    const ui = objectsFor(document).get(uiId);
    const method = methodByName.get(methodName);
    if (ui && method && method.types.includes(ui.type)) fn = method;
  }
  if (!fn && !name.includes('.')) fn = userSymbols(document).functions.get(name);
  if (!fn) return null;
  return {fn, name, activeParameter};
}
function signature(document, position) {
  const found = calledFunction(document, position);
  if (!found) return null;
  const {fn,name,activeParameter} = found;
  const params = fn.params || [];
  const info = new vscode.SignatureInformation(name + '(' + params.join(', ') + ')', fn.description || 'fScript call');
  info.parameters = params.map(value => new vscode.ParameterInformation(value));
  const help = new vscode.SignatureHelp();
  help.signatures = [info];
  help.activeSignature = 0;
  help.activeParameter = Math.min(activeParameter,Math.max(0,params.length-1));
  return help;
}
function hover(document, position) {
  const range = document.getWordRangeAtPosition(position, /[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)?/);
  if (!range) return null;
  const name = document.getText(range);
  if (document.languageId === 'fscript-ui') {
    if (catalog.uiFields.includes(name)) return new vscode.Hover(new vscode.MarkdownString('**' + name + '** — ' + (uiKeyHelp[name] || 'fOS UI layout field.')),range);
    return null;
  }
  const native = nativeByName.get(name.toLowerCase());
  if (native) return new vscode.Hover(new vscode.MarkdownString('**' + native.name + '(' + native.params.join(', ') + ')**\n\n' + native.description),range);
  const [object,member] = name.split('.');
  if (member && objectsFor(document).has(object)) {
    const entry = objectsFor(document).get(object);
    const method = methodByName.get(member);
    if (method?.types.includes(entry.type)) return new vscode.Hover('**' + object + '.' + member + '(' + method.params.join(', ') + ')** — ' + entry.type + ' method.',range);
    if (catalog.properties.includes(member)) return new vscode.Hover('**'+object+'.'+member+'** — '+(propertyHelp[member]||'UI property.'),range);
  }
  const ui = objectsFor(document).get(name);
  if (ui) return new vscode.Hover('**'+name+'** — '+ui.type+' widget (layout.ui, line '+(ui.line+1)+').',range);
  return null;
}
function definition(document,position) {
  if (document.languageId !== 'fscript') return null;
  const range=document.getWordRangeAtPosition(position);
  if (!range) return null;
  const id=document.getText(range);
  const obj=objectsFor(document).get(id);
  const layout=layoutFor(document.uri.fsPath);
  if (obj && layout) return new vscode.Location(vscode.Uri.file(layout),new vscode.Position(obj.line,0));
  return null;
}

function resolveTool(source, name) {
  const key = name === 'fosc' ? 'foscPath' : 'fosrunPath';
  const configured = config().get(key, '').trim();
  if (configured) return configured;
  let parent = path.dirname(source);
  for (let index=0;index<8;index++) {
    for (const folder of [parent, path.join(parent,'fScript_Development_Environment','fosc')]) {
      for (const sub of ['build', 'build-cmake', '']) {
        const file = path.join(folder,sub,name + (process.platform === 'win32' ? '.exe' : ''));
        if (exists(file)) return file;
      }
    }
    if (path.dirname(parent) === parent) break;
    parent = path.dirname(parent);
  }
  return null;
}
function runFile(binary, args, timeout=30000) {
  return new Promise(resolve => execFile(binary,args,{encoding:'utf8',timeout,maxBuffer:2*1024*1024},
    (error, stdout,stderr) => resolve({ok:!error,output:(stderr||'')+'\n'+(stdout||''),error}))); 
}
function errorsInOutput(output, source) {
  const diagnostics = new Map();
  const regex = /Error\s+(FS\d+):\s*([^\r\n]+)\s*\r?\nFile:\s*([^\r\n]+)\s*\r?\nLine\s+(\d+),\s*Column\s+(\d+)/g;
  for (const match of output.matchAll(regex)) {
    const file = path.isAbsolute(match[3]) ? match[3] : path.resolve(path.dirname(source),match[3]);
    const loc = new vscode.Range(Math.max(0,Number(match[4])-1),Math.max(0,Number(match[5])-1),Math.max(0,Number(match[4])-1),Math.max(0,Number(match[5])));
    const issue = new vscode.Diagnostic(loc,match[2],vscode.DiagnosticSeverity.Error);
    issue.code = match[1]; issue.source='fosc';
    if (!diagnostics.has(file)) diagnostics.set(file,[]);
    diagnostics.get(file).push(issue);
  }
  return diagnostics;
}
async function activateRuntime(context) {
  const channel = vscode.window.createOutputChannel('fOS fScript');
  const diagnostics = vscode.languages.createDiagnosticCollection('fosc');
  context.subscriptions.push(channel,diagnostics);
  let previewProcess=null;
  context.subscriptions.push({dispose(){ if(previewProcess) previewProcess.kill(); }});

  async function checkOrBuild(input, mode='check', interactive=true) {
    const source=typeof input==='string' ? input : sourceFor(input);
    if(!source) { if(interactive) vscode.window.showWarningMessage('Open an app main.fscript or layout.ui first.'); return null; }
    const tool=resolveTool(source,'fosc');
    if(!tool) {
      if(interactive) vscode.window.showWarningMessage('fosc was not found. Build it with make in fScript_Development_Environment/fosc, or set fscript.foscPath.');
      return null;
    }
    const current=vscode.workspace.textDocuments.find(d=>d.uri.fsPath===source);
    if(current?.isDirty && interactive) await current.save();
    const layout=layoutFor(source);
    const args=[mode,source];
    if(layout) args.push('--ui',layout);
    if(mode==='build') args.push('-o',path.join(path.dirname(source),'main.fapp'));
    channel.appendLine('> '+path.basename(tool)+' '+args.map(s=>JSON.stringify(s)).join(' '));
    const outcome=await runFile(tool,args);
    channel.appendLine(outcome.output.trim());
    diagnostics.clear();
    const parsed=errorsInOutput(outcome.output,source);
    for(const [name,items] of parsed) diagnostics.set(vscode.Uri.file(name),items);
    if(interactive) {
      if(outcome.ok) vscode.window.showInformationMessage('fScript '+mode+' successful.');
      else { channel.show(true); vscode.window.showErrorMessage('fScript '+mode+' failed; see Problems and fOS fScript output.'); }
    }
    return {...outcome, source, layout, tool};
  }
  async function fromActive(mode) {
    const editor=vscode.window.activeTextEditor;
    if(!editor) return vscode.window.showWarningMessage('Open main.fscript or layout.ui first.');
    return checkOrBuild(editor.document,mode,true);
  }
  context.subscriptions.push(vscode.commands.registerCommand('fscript.check',()=>fromActive('check')));
  context.subscriptions.push(vscode.commands.registerCommand('fscript.build',()=>fromActive('build')));
  context.subscriptions.push(vscode.commands.registerCommand('fscript.configureCompiler',async()=>{
    const file=await vscode.window.showOpenDialog({canSelectFiles:true,canSelectFolders:false,openLabel:'Select fosc executable'});
    if(file?.[0]) await config().update('foscPath',file[0].fsPath,vscode.ConfigurationTarget.Workspace);
  }));
  context.subscriptions.push(vscode.commands.registerCommand('fscript.verify',async()=>{
    const editor=vscode.window.activeTextEditor;
    if(!editor)return;
    const source=sourceFor(editor.document);
    if(!source)return;
    const executable=resolveTool(source,'fosc');
    const target=path.join(path.dirname(source),'main.fapp');
    if(!executable || !exists(target))return vscode.window.showWarningMessage('Build the app and configure fosc before verifying.');
    const result=await runFile(executable,['verify',target]);
    channel.appendLine(result.output);
    if(result.ok) vscode.window.showInformationMessage('main.fapp verification succeeded.');
    else {channel.show(true);vscode.window.showErrorMessage('main.fapp verification failed.');}
  }));
  async function preview(size){
    const editor=vscode.window.activeTextEditor;
    if(!editor)return;
    const compiled=await checkOrBuild(editor.document,'build',true);
    if(!compiled?.ok)return;
    if(!compiled.layout)return vscode.window.showErrorMessage('fosrun requires layout.ui or main.ui.');
    const runner=resolveTool(compiled.source,'fosrun');
    if(!runner)return vscode.window.showWarningMessage('fosrun was not found. Run make in fScript_Development_Environment/fosc or set fscript.fosrunPath.');
    if(previewProcess){previewProcess.kill();previewProcess=null;}
    const port=config().get('previewPort',8765);
    const args=[path.join(path.dirname(compiled.source),'main.fapp'),'--ui',compiled.layout,'--size',size,'--serve','--port',String(port)];
    if(config().get('previewOpenBrowser',true))args.push('--open');
    previewProcess=spawn(runner,args,{cwd:path.dirname(compiled.source),stdio:['ignore','pipe','pipe']});
    previewProcess.stdout.on('data',part=>channel.append(part.toString()));
    previewProcess.stderr.on('data',part=>channel.append(part.toString()));
    previewProcess.on('error',error=>{channel.appendLine('fosrun failed: '+error.message);channel.show(true);});
    previewProcess.on('close',code=>{channel.appendLine('fosrun exited: '+code);previewProcess=null;});
    channel.appendLine('Preview '+size+' at http://127.0.0.1:'+port);
    channel.show(true);
  }
  context.subscriptions.push(vscode.commands.registerCommand('fscript.previewCrow',()=>preview('800x480')));
  context.subscriptions.push(vscode.commands.registerCommand('fscript.previewWave',()=>preview('1024x600')));

  context.subscriptions.push(vscode.languages.registerCompletionItemProvider('fscript',{provideCompletionItems:scriptCompletions},'.'));
  context.subscriptions.push(vscode.languages.registerCompletionItemProvider('fscript-ui',{provideCompletionItems:uiCompletions},'=', ';'));
  context.subscriptions.push(vscode.languages.registerHoverProvider(['fscript','fscript-ui'],{provideHover:hover}));
  context.subscriptions.push(vscode.languages.registerSignatureHelpProvider('fscript',{provideSignatureHelp:signature},'(', ','));
  context.subscriptions.push(vscode.languages.registerDefinitionProvider('fscript',{provideDefinition:definition}));
  context.subscriptions.push(vscode.workspace.onDidSaveTextDocument(async document=>{
    if(!config().get('checkOnSave',true))return;
    if(!['fscript','fscript-ui'].includes(document.languageId))return;
    await checkOrBuild(document,'check',false);
  }));
}
function activate(context){return activateRuntime(context);}
function deactivate(){}
module.exports={activate,deactivate, __test:{parseLayout,scriptCompletions,uiCompletions,errorsInOutput,signature,resolveTool}};
