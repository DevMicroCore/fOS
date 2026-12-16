'use strict';
const assert=require('assert');
const fs=require('fs');
const path=require('path');
const Module=require('module');
const originalLoad=Module._load;
class SnippetString { constructor(value){this.value=value;} }
class MarkdownString {constructor(value){this.value=value;}}
class CompletionItem {constructor(label,kind){this.label=label;this.kind=kind;}}
class Position {constructor(line,character){this.line=line;this.character=character;}}
class Range {constructor(a,b,c,d){if(a instanceof Position){this.start=a;this.end=b;}else{this.start=new Position(a,b);this.end=new Position(c,d);}}}
class ParameterInformation {constructor(label){this.label=label;}}
class SignatureInformation {constructor(label,documentation){this.label=label;this.documentation=documentation;this.parameters=[];}}
class SignatureHelp {constructor(){this.signatures=[];}}
class Diagnostic {constructor(range,message,severity){this.range=range;this.message=message;this.severity=severity;}}
const vscode={
 SnippetString,MarkdownString,CompletionItem,Position,Range,ParameterInformation,SignatureInformation,SignatureHelp,Diagnostic,
 CompletionItemKind: Object.fromEntries(['Event','Function','Variable','Property','Method','Value','Keyword','Module'].map((x,i)=>[x,i+1])),
 DiagnosticSeverity:{Error:0},workspace:{getConfiguration:()=>({get:(_,defaultValue)=>defaultValue})}
};
Module._load=function(request,parent,isMain){if(request==='vscode')return vscode;return originalLoad.call(this,request,parent,isMain);};
const ext=require('../src/extension.js').__test;
Module._load=originalLoad;
const root=path.resolve(__dirname,'../../../apps/clock');
const source=fs.readFileSync(path.join(root,'main.fscript'),'utf8');
function doc(file,content,languageId='fscript'){
 return {uri:{fsPath:file},languageId,getText(r){if(!r)return content;const lines=content.split('\n');return lines.slice(0,r.end.line+1).map((v,i)=>i===r.end.line?v.slice(0,r.end.character):v).join('\n');},lineAt(n){return {text:content.split('\n')[n] || ''}}};
}
function scriptItems(prefix){const d=doc(path.join(root,'main.fscript'),prefix);return ext.scriptCompletions(d,new Position(0,prefix.length));}
function uiItems(prefix){const d=doc(path.join(root,'layout.ui'),prefix,'fscript-ui');return ext.uiCompletions(d,new Position(0,prefix.length));}
const layout=fs.readFileSync(path.join(root,'layout.ui'),'utf8');
const objects=ext.parseLayout(layout);
assert(objects.size>10);
assert.equal(objects.get('cal_month').type,'calendar');
assert.equal(objects.get('roller_hours').type,'roller');
assert.equal(objects.get('btn_timer_reset').type,'button');
for (const name of ['time_millis','time_elapsed','time_format_hms','audio_play','audio_stop','time_hms','time_year']) {
 const item=scriptItems('var t = ')[name];
 assert(scriptItems('var t = ').some(item=>item.label===name),name);
}
assert(scriptItems('cal_month.').some(x=>x.label==='set_today'));
assert(!scriptItems('cal_month.').some(x=>x.label==='set_numbers'));
assert(scriptItems('roller_hours.').some(x=>x.label==='set_numbers'));
assert(!scriptItems('roller_hours.').some(x=>x.label==='set_today'));
assert(scriptItems('btn_watch_toggle.').some(x=>x.label==='text'));
assert(!scriptItems('btn_watch_toggle.').some(x=>x.label==='set_numbers'));
assert.deepStrictEqual(scriptItems('on app.').map(x=>x.label).sort(),['close','start','theme_changed','timer'].sort());
assert(scriptItems('on cal_month.').some(x=>x.label==='click'));
assert(!scriptItems('on roller_hours.').some(x=>x.label==='ready'));
assert(scriptItems('Serial.').some(x=>x.label==='printf'));
assert(scriptItems('timer.').some(x=>x.label==='start'));
assert(uiItems('type=').some(x=>x.label==='calendar'));
assert(uiItems('type=').some(x=>x.label==='roller'));
assert(uiItems('x=').some(x=>x.label==='100%'));
const sig='time_format_hms(';
assert(ext.signature(doc(path.join(root,'main.fscript'),sig),new Position(0,sig.length)).signatures[0].label.includes('seconds'));
const cal='cal_month.set_today(';
assert(ext.signature(doc(path.join(root,'main.fscript'),cal),new Position(0,cal.length)).signatures[0].label.includes('year, month, day'));
const out='Error FS512: Unknown UI object.\nFile: '+path.join(root,'main.fscript')+'\nLine 7, Column 4';
const diags=ext.errorsInOutput(out,path.join(root,'main.fscript'));
assert.equal(diags.get(path.join(root,'main.fscript'))[0].code,'FS512');
console.log('smoke.test.js: Clock, UI-specific IntelliSense, 4.2 APIs and fosc diagnostics OK');
