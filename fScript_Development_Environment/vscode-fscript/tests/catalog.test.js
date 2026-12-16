'use strict';
const assert = require('assert');
const fs = require('fs');
const path = require('path');
const catalog = require('../src/catalog.json');
const root = path.resolve(__dirname, '../../../fScript_Development_Environment/fosc');
const compiler = fs.readFileSync(path.join(root,'bytecode/Bytecode.cpp'),'utf8');
const ui = fs.readFileSync(path.join(root,'compiler/UiSymbols.cpp'),'utf8');
const lex = fs.readFileSync(path.join(root,'lexer/Lexer.cpp'),'utf8');
const semantic = fs.readFileSync(path.join(root,'semantic/SemanticAnalyzer.cpp'),'utf8');
const nativePart = compiler.split('bool parseNativeFunction(')[1].split('std::uint32_t fnv1a32')[0];
const nativeList = [...nativePart.matchAll(/\b(?:if|else if)\s*\(value == "([^"]+)"\)\s*\{[^}]*?\*arity\s*=\s*(\d+);/g)];
assert(nativeList.length > 30);
assert.deepStrictEqual(catalog.natives.map(n => [n.name,n.arity]), nativeList.map(n=>[n[1],Number(n[2])]));
for(const method of catalog.methods) {
  assert(compiler.includes('value == "' + method.name + '"'), method.name);
  assert(semantic.includes('UiMethod::' + method.name.replace(/(^|_)([a-z])/g, (_,__,b)=>b.toUpperCase())) || method.name === 'set_numbers' || method.name === 'set_today' || ['camera_open','camera_save'].includes(method.name),method.name);
  assert(Array.isArray(method.types) && method.types.length > 0);
}
for(const type of catalog.types) assert(ui.includes('"'+type+'"'),type);
for(const prop of catalog.properties) assert(compiler.includes('value == "'+prop+'"'),prop);
for(const event of catalog.events) assert(compiler.includes('value == "'+event+'"'),event);
for(const keyword of catalog.keywords) assert(lex.includes('{"'+keyword+'"'),keyword);
assert(catalog.natives.find(n=>n.name==='audio_play').params.length === 1);
assert(catalog.methods.find(n=>n.name==='set_today').params.length === 3);
console.log('catalog.test.js: native API, UI methods/types/events and keywords match fosc');
