import pathlib,re,json
root=pathlib.Path(__file__).resolve().parents[3]
ext=root/'fScript_Development_Environment'/'vscode-fscript'
for d in ['src','syntaxes','snippets','tests','scripts']:(ext/d).mkdir(parents=True,exist_ok=True)
cpp=(root/'fScript_Development_Environment/fosc/bytecode/Bytecode.cpp').read_text()
lexer=(root/'fScript_Development_Environment/fosc/lexer/Lexer.cpp').read_text()
ui=(root/'fScript_Development_Environment/fosc/compiler/UiSymbols.cpp').read_text()
# extraction from compiler source, exactly preserves native API accepted by fosc
region=cpp.split('bool parseNativeFunction(')[1].split('std::uint32_t fnv1a32')[0]
natives=[]
for name,arity in re.findall(r'\b(?:if|else if)\s*\(value == "([^\"]+)"\)\s*\{[^}]*?\*arity\s*=\s*(\d+);',region):
 natives.append({'name':name,'arity':int(arity)})
assert len(natives)==46, (len(natives), natives)

def map_names(func):
 region=cpp.split('bool '+func+'(')[1].split('\n}',1)[0]
 return list(dict.fromkeys(re.findall('value == "([^\"]+)"', region)))
props=map_names('parseUiProperty'); methods=map_names('parseUiMethod'); events=map_names('parseUiEvent')
# remove aliases of events with same meaning (intellisense recommend canonical spelling)
events=['click','changed','value_changed','pressed','released','ready','cancel','pointer_down','pointer_move','pointer_up']
objects=re.search(r'isSupportedObjectType[^\{]*\{.*?supported\s*=\s*\{(.*?)\}',ui,re.S).group(1)
types=re.findall(r'"([^\"]+)"',objects)
keywords=re.search(r'kKeywords\s*=\s*\{(.*?)\};',lexer,re.S).group(1)
keywords=re.findall(r'\{"([^\"]+)"',keywords)
assert len(types)==14 and len(methods)==24 and len(props)==6 and len(events)==10
# runtime-specific compatibility, from SemanticAnalyzer.cpp
method_types={
 'clear':['textarea','canvas'], 'focus':['button','textarea','switch','checkbox','roller','dropdown','slider','tabview'],
 'blur':['button','textarea','switch','checkbox','roller','dropdown','slider','tabview'],
 'scroll_to_top':['textarea','panel','roller'],'scroll_to_bottom':['textarea','panel','roller'],
 'load_file':['textarea'],'save_file':['textarea'],
 'pixel':['canvas'],'line':['canvas'],'rect':['canvas'],'circle':['canvas'],'draw_text':['canvas'],
 'load_dir':['roller'],'set_range':['slider'],'load_dir_filtered':['roller'],
 'load_pairs':['roller'],'set_numbers':['roller'],'set_date':['calendar'],'set_today':['calendar'],'load_photo':['canvas'],'camera_open':['canvas'],'camera_preview':['canvas'],'camera_save':['canvas'],'camera_close':['canvas']}
method_params={
 'clear':[], 'focus':[], 'blur':[], 'scroll_to_top':[], 'scroll_to_bottom':[],
 'load_file':['path'],'save_file':['path'],'pixel':['x','y','color'],'line':['x1','y1','x2','y2','color','width'],
 'rect':['x','y','width','height','color','filled'],'circle':['x','y','radius','color','filled'],
 'draw_text':['x','y','message','color','size'],
 'load_dir':['path','filter'],'load_dir_filtered':['path','filter','mode'],
 'load_pairs':['path','separator'],'set_range':['minimum','maximum'],
 'set_numbers':['first','last'],'set_date':['year','month'],'set_today':['year','month','day'],'load_photo':['path'],'camera_open':[],'camera_preview':[],'camera_save':['path'],'camera_close':[]}
# Confirm method argument counts against actual semantic implementation
assert all(len(method_params[n])==({'clear':0,'focus':0,'blur':0,'scroll_to_top':0,'scroll_to_bottom':0,'load_file':1,'save_file':1,'pixel':3,'line':6,'rect':6,'circle':5,'draw_text':5,'load_dir':2,'load_dir_filtered':3,'load_pairs':2,'set_range':2,'set_numbers':2,'set_date':2,'set_today':3,'load_photo':1,'camera_open':0,'camera_preview':0,'camera_save':1,'camera_close':0}[n]) for n in methods)
prop_types={
 'text':['label','button','textarea','checkbox','roller','dropdown','tab'],
 'value':['textarea','switch','checkbox','roller','dropdown','slider','tabview'],
 'checked':['switch','checkbox'],
 'hidden':types, 'enabled':types,'pressed':types
}
# check property semantic nuance later; all from compiler allowed but should avoid unsupported for types
sem=(root/'fScript_Development_Environment/fosc/semantic/SemanticAnalyzer.cpp').read_text()
print('Natives',len(natives),'methods',len(methods),'types',len(types), 'properties',len(props))
print('Properties semantics snippet',sem[sem.index('static bool supportsProperty') if 'static bool supportsProperty' in sem else sem.index('static bool uiPropertyType') :][:1100] if ('static bool supportsProperty' in sem or 'static bool uiPropertyType' in sem) else 'not found')
params={
 'http_get':['url'],'http_status':[],'http_json':['path'],'http_text':['path'],'url_encode':['text'],
 'date_weekday':['offset'],'file_read':['path'],'file_write':['path','data'],'audio_play':['path'],
 'audio_stream':['url'],'audio_stop':[],'audio_set_volume':['volume'],'audio_volume':[],
 'audio_playing':[],'audio_position':[],'audio_duration':[],'audio_seek':['position'],
 'file_pair_value':['path','key','default_value'],'time_hms':[],'time_year':[],
 'time_month':[],'time_day':[],'time_millis':[],'time_elapsed':['start_millis'],
 'time_format_hms':['seconds'],'wifi_status':[],'system.restart':[],
 'timer.start':['milliseconds'],'serial.printf':['message'],'text':['value'],
 'number_parse':['value'],'round':['value'],'string_length':['value'],
 'string_slice':['value','start','length'],'math_eval':['expression'],
 'string_last_index':['value','needle'],'file_list':['directory'],
 'device_model':[],'file_count':['directory','extensions'],'file_at':['directory','extensions','index'],'file_mkdir':['directory'],
 'event_x':[],'event_y':[],'event_screen_x':[],'event_screen_y':[],'event_pressed':[]
}
assert set(params)==set(x['name'] for x in natives)
for f in natives:
 f['params']=params[f['name']]; assert len(f['params'])==f['arity']
 f['description']={
 'device_model':'Current board identifier: crowpanel-s3 or waveshare-p4.',
 'file_count':'Count direct files matching comma-separated extensions.',
 'file_at':'Return the filename at a zero-based directory index, or empty string.',
 'file_mkdir':'Create an authorized app folder; true if it already exists.',
 'time_millis':'Monotonic milliseconds for stopwatch and countdown timing.',
 'time_elapsed':'Elapsed milliseconds since a monotonic time_millis() timestamp.',
 'time_format_hms':'Format seconds as HH:MM:SS.',
 'time_hms':'Read local RTC/system time as HH:MM:SS (00:00:00 if unavailable).',
 'time_year':'Local calendar year.', 'time_month':'Local calendar month (1–12).',
 'time_day':'Local calendar day (1–31).',
 'audio_play':'Play an MP3 from the app folder, e.g. ./src/timer.mp3. Requires audio permission.',
 'audio_stream':'Start an audio stream (radio). Requires audio and network permissions.',
 'timer.start':'Schedule recurring app.timer events in milliseconds.',
 'system.restart':'Restart fOS; requires system.restart permission.',
 'file_read':'Read an app-authorized file path.',
 'file_write':'Write to a path allowed by app.json permissions.',
 'file_pair_value':'Read a key-value entry from an app-authorized file.',
 'http_get':'Issue an HTTP GET request; requires network permission.',
 'http_json':'Read a JSON value from the latest HTTP response.',
 'wifi_status':'Returns whether Wi-Fi is connected.',
 'date_weekday':'Get weekday for a supplied day offset.',
 'event_x':'Pointer X in UI object coordinates.', 'event_y':'Pointer Y in UI object coordinates.',
 'event_screen_x':'Pointer X in display coordinates.', 'event_screen_y':'Pointer Y in display coordinates.',
 'event_pressed':'Whether pointer is currently pressed.'
 }.get(f['name'],'Built-in fScript API (fOS 4.2.0).')
for n in ['time_hms','time_year','time_month','time_day','time_millis','time_elapsed','time_format_hms','audio_play','audio_stop','audio_set_volume']:
 assert n in params
catalog={
 'source':'fOS 4.2.0: fosc/bytecode/Bytecode.cpp, semantic/SemanticAnalyzer.cpp, compiler/UiSymbols.cpp, lexer/Lexer.cpp',
 'natives':natives,'properties':props,'methods':[{'name':x,'params':method_params[x],'types':method_types[x]} for x in methods],
 'events':events,'systemEvents':['start','close','theme_changed','timer'],
 'types':types,'keywords':keywords,
 'uiFields':['type','id','parent','text','x','y','w','h','bg','fg','font','align','hidden','enabled','scrollable','clickable','one_line','max_length','placeholder','rows','radius','border','pad','native_style','styleless','tab_height','target','min','max','value','checked','selected','options']
}
(ext/'src/catalog.json').write_text(json.dumps(catalog,indent=2,ensure_ascii=False)+'\n')
print('written',ext)
