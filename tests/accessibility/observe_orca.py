#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.0-or-later
"""Observe real Orca/Speech Dispatcher/eSpeak-NG with native controls.

Uses a fresh owned Xvfb, session/accessibility bus and ALSA file PCM sink.
Does not replace a desktop client, change HOME or write user preferences.
Requires Linux, Orca, speech-dispatcher-espeak-ng, Python GI (Gio), Xvfb,
Openbox, xdotool and gdbus. Compile native_controls.c against the exact
installed toolkit first; this observer deliberately never builds a library.
All output/temp paths must be explicitly supplied and fresh. Keep --runtime
short enough for the GTK accessibility UNIX socket. No audio device is used.
A passed native chrome baseline does not qualify a full application or human
screen-reader usability; receipt.json lists the intentionally unaccepted scope.
"""
import argparse,json,os,pathlib,signal,subprocess,sys
if '--inside' not in sys.argv:
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('--fixture',type=pathlib.Path,required=True)
 parser.add_argument('--prefix',type=pathlib.Path,required=True)
 parser.add_argument('--out',type=pathlib.Path,required=True)
 parser.add_argument('--runtime',type=pathlib.Path,required=True)
 args=parser.parse_args()
 fixture=args.fixture.resolve(strict=True)
 prefix=args.prefix.resolve(strict=True)
 if not args.prefix.is_absolute():parser.error('prefix must be absolute')
 if not args.out.is_absolute() or not args.runtime.is_absolute():parser.error('output/runtime paths must be absolute')
 if len(os.fsencode(args.runtime))>60 or len(os.fsencode(args.out/'spd.sock'))>100:parser.error('choose shorter owned output/runtime paths for UNIX sockets')
 args.out.mkdir(mode=0o700);args.runtime.mkdir(mode=0o700)
 env=dict(os.environ,GSETTINGS_BACKEND='memory',LC_ALL='C.UTF-8',ORCA_TEST_ROOT=str(args.out),ORCA_TEST_FIXTURE=str(fixture),ORCA_TEST_PREFIX=str(prefix),LD_LIBRARY_PATH=str(prefix/'lib'),PYTHONDONTWRITEBYTECODE='1')
 for key in ('LD_PRELOAD','DBUS_SESSION_BUS_ADDRESS','DBUS_STARTER_ADDRESS','DBUS_STARTER_BUS_TYPE','AT_SPI_BUS_ADDRESS','DISPLAY'):
  env.pop(key,None)
 for key,folder in [('TMPDIR','tmp'),('XDG_CONFIG_HOME','config_home'),('XDG_DATA_HOME','data_home'),('XDG_CACHE_HOME','cache_home'),('XDG_STATE_HOME','state_home')]:
  path=args.out/folder;path.mkdir(mode=0o700);env[key]=str(path)
 env['XDG_RUNTIME_DIR']=str(args.runtime)
 command=['xvfb-run','-a','-s','-screen 0 1280x1000x24','--','dbus-run-session','--',sys.executable,str(pathlib.Path(__file__).resolve()),'--inside']
 process=subprocess.Popen(command,env=env,start_new_session=True)
 try:
  result=process.wait(timeout=180)
 except subprocess.TimeoutExpired:
  os.killpg(process.pid,signal.SIGTERM)
  try:process.wait(timeout=12)
  except subprocess.TimeoutExpired:
   os.killpg(process.pid,signal.SIGKILL);process.wait(timeout=5)
  # Each service is its own process group. Retain exact /proc start identity so
  # a timeout can clean owned groups without signalling a reused or user PID.
  registry=args.out/'owned-processes.jsonl'
  if registry.exists():
   for line in registry.read_text().splitlines():
    item=json.loads(line)
    try:
     fields=(pathlib.Path('/proc')/str(item['pid'])/'stat').read_text().rsplit(') ',1)[1].split()
     if fields[19]==item['start'] and int(fields[2])==item['pid']:
      os.killpg(item['pid'],signal.SIGKILL)
    except (OSError,IndexError):pass
  raise SystemExit('isolated screen-reader observation timed out; owned services stopped')
 raise SystemExit(result)

import datetime,hashlib,json,os,pathlib,select,shutil,signal,subprocess,time
import sys
base=pathlib.Path(__file__).resolve().parent
root=pathlib.Path(os.environ['ORCA_TEST_ROOT'])
if not root.is_dir():raise RuntimeError('Outer isolation root missing')
for name in ('tmp','config','config/modules','logs','orca-prefs'):(root/name).mkdir(mode=0o700,exist_ok=True)
users=[]
for path in pathlib.Path('/proc').glob('[0-9]*'):
 try:
  command=(path/'cmdline').read_bytes().split(b'\0')
  name=pathlib.Path(os.fsdecode(command[0])).name
  if name in ('orca','speech-dispatcher','sd_espeak-ng'):
   users.append({'pid':int(path.name),'command':[os.fsdecode(x) for x in command if x]})
 except (OSError,IndexError):pass
if users:raise RuntimeError('Assistive process already present: '+str(users))
env=dict(os.environ,TMPDIR=str(root/'tmp'),XDG_RUNTIME_DIR=os.environ['XDG_RUNTIME_DIR'],GSETTINGS_BACKEND='memory',LC_ALL='C.UTF-8',GIO_USE_VFS='local',PYTHONDONTWRITEBYTECODE='1')
for k in ('AT_SPI_BUS_ADDRESS','DBUS_STARTER_ADDRESS','DBUS_STARTER_BUS_TYPE','NO_AT_BRIDGE','SPEECHD_HOST','SPEECHD_PORT','SPEECHD_SOCKET'):
 env.pop(k,None)
for key in ('CONFIG_HOME','DATA_HOME','CACHE_HOME','STATE_HOME'):
 path=root/key.lower();path.mkdir(mode=0o700,exist_ok=True);env['XDG_'+key]=str(path)
env.update(SPEECHD_ADDRESS='unix_socket:'+str(root/'spd.sock'),ALSA_CONFIG_PATH=str(root/'alsa.conf'),PULSE_SERVER='unix:'+str(root/'unavailable-pulse'),PIPEWIRE_REMOTE=str(root/'unavailable-pipewire'))
(root/'config/modules/espeak-ng.conf').write_text(pathlib.Path('/etc/speech-dispatcher/modules/espeak-ng.conf').read_text().replace('Debug 0','Debug 1',1))
(root/'alsa.conf').write_text('pcm.capture { type file slave.pcm { type null } file "'+str(root/'speech.raw')+'" format "raw" }\n')
sd_module=next((p for p in ('/usr/lib/speech-dispatcher-modules/sd_espeak-ng','/usr/libexec/speech-dispatcher-modules/sd_espeak-ng') if pathlib.Path(p).is_file()),'/usr/lib/speech-dispatcher-modules/sd_espeak-ng')
(root/'config/speechd.conf').write_text('LogLevel 5\nLogDir "'+str(root/'logs')+'"\nAddModule "espeak-ng" "'+sd_module+'" "'+str(root/'config/modules/espeak-ng.conf')+'"\nDefaultModule "espeak-ng"\nDefaultLanguage "en-US"\nAudioOutputMethod "alsa"\nAudioALSADevice "capture"\nDisableAutoSpawn\n')
record={'started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'display':env['DISPLAY'],'session_bus':env['DBUS_SESSION_BUS_ADDRESS'],'processes_before':users,'steps':[],'orchestration_completed':False,'scope':'Orca and eSpeak-NG with native Motif menu bar, popup menu, modal dialog, list, disclosure, scrollbar adjustments, and per-edit text notifications on an isolated X11 display.'}
processes=[]
def launch(args,name,**kw):
 p=subprocess.Popen(args,env=env,stdout=kw.pop('stdout',(root/(name+'.stdout')).open('w')),stderr=(root/(name+'.stderr')).open('w'),start_new_session=True,**kw)
 processes.append(p);record.setdefault('processes',[]).append({'name':name,'pid':p.pid,'command':args})
 start=(pathlib.Path('/proc')/str(p.pid)/'stat').read_text().rsplit(') ',1)[1].split()[19]
 with (root/'owned-processes.jsonl').open('a') as registry:registry.write(json.dumps({'pid':p.pid,'start':start})+'\n')
 return p
def run(args,name=None):
 r=subprocess.run(args,env=env,text=True,capture_output=True,timeout=10)
 if name:(root/(name+'.log')).write_text(r.stdout+r.stderr)
 if r.returncode:raise RuntimeError(str(args)+': '+r.stderr)
 return r.stdout

def read(p):
 if not select.select([p.stdout],[],[],8)[0]:raise RuntimeError('Native fixture output timeout')
 line=p.stdout.readline()
 if not line:raise RuntimeError('Native fixture exited '+str(p.poll()))
 return json.loads(line)

def snapshot(p):
 p.stdin.write('snapshot\n');p.stdin.flush();return read(p)

def step(name,args):
 start=time.monotonic();run(args,name);time.sleep(1.2)
 debug=(root/'orca.debug').read_text(errors='replace') if (root/'orca.debug').exists() else ''
 record['steps'].append({'name':name,'command':args,'seconds':time.monotonic()-start,'snapshot':snapshot(fixture),'speech_lines':[s for s in debug.splitlines()[offsets[0]:] if 'SPEECH OUTPUT:' in s or 'SPEECH DISPATCHER: Speaking' in s]})
 offsets[0]=len(debug.splitlines())

def click(name):
 wid=ids[name]['window'];step('focus-'+name,['xdotool','mousemove','--window',str(wid),'15','12','click','1'])

def key(name,keys):step(name,['xdotool','key','--clearmodifiers',keys])

def stop(p):
 if p.poll() is not None:return
 try:os.killpg(p.pid,signal.SIGTERM)
 except ProcessLookupError:pass
 try:p.wait(timeout=5)
 except subprocess.TimeoutExpired:
  os.killpg(p.pid,signal.SIGKILL);p.wait(timeout=5)

signal.signal(signal.SIGTERM,lambda *_:(_ for _ in ()).throw(SystemExit(143)))
began=time.monotonic()
try:
 raw=run(['gdbus','call','--session','--dest','org.a11y.Bus','--object-path','/org/a11y/bus','--method','org.a11y.Bus.GetAddress'],'private-bus-address')
 import ast
 address=ast.literal_eval(raw.strip())[0]
 if env['XDG_RUNTIME_DIR'] not in address or ('/run/user/'+str(os.getuid())+'/at-spi') in address:raise RuntimeError('Accessibility bus not in private runtime: '+address)
 env['AT_SPI_BUS_ADDRESS']=address;record['accessibility_bus']=address
 run(['gdbus','introspect','--address',address,'--dest','org.a11y.atspi.Registry','--object-path','/org/a11y/atspi/accessible/root'],'private-registry')
 openbox_cmd=['openbox','--sm-disable']
 rc_xml=next((p for p in ('/etc/xdg/openbox/rc.xml','/usr/share/openbox/rc.xml') if pathlib.Path(p).is_file()),None)
 if rc_xml:openbox_cmd.extend(['--config-file',rc_xml])
 launch(openbox_cmd,'openbox');time.sleep(.4)
 speech=launch(['speech-dispatcher','--run-single','--socket-path',str(root/'spd.sock'),'--config-dir',str(root/'config'),'--log-dir',str(root/'logs'),'--pid-file',str(root/'speechd.pid'),'--timeout','0','--log-level','5'],'speechd')
 for _ in range(100):
  if (root/'spd.sock').exists():break
  if speech.poll() is not None:raise RuntimeError('Speech server exited')
  time.sleep(.05)
 orca_help=run(['orca','--help'],'orca-help')
 orca_command=['orca','--debug-file',str(root/'orca.debug')]
 if '--speech-system' in orca_help:
  orca_command.extend(['--speech-system','speechdispatcherfactory'])
 if '--user-prefs' in orca_help:
  orca_command.extend(['--user-prefs',str(root/'orca-prefs'),
                       '--enable','speech','--disable','braille,sound'])
 orca=launch(orca_command,'orca')
 time.sleep(3)
 if orca.poll() is not None:raise RuntimeError('Orca exited '+str(orca.returncode))
 fixture=launch([env.get('ORCA_TEST_FIXTURE',str(base/'native-controls'))],'fixture',stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
 ids=read(fixture);record['fixture_identity']=ids
 executable=pathlib.Path('/proc')/str(fixture.pid)/'exe'
 actual_executable=executable.resolve(strict=True)
 if actual_executable!=pathlib.Path(env['ORCA_TEST_FIXTURE']).resolve(strict=True):raise RuntimeError('Fixture PID executable mismatch')
 mapped=[]
 for line in (pathlib.Path('/proc')/str(fixture.pid)/'maps').read_text().splitlines():
  path=line.split()[-1]
  if '/libXm.so.' in path and path not in mapped:mapped.append(path)
 # CK Core Motif's installed ABI is libXm.so.9.  Keep this identity check
 # aligned with the public ABI contract; accepting an older SONAME here would
 # allow the observer to report a pass against a different toolkit.
 expected_library=(pathlib.Path(env['ORCA_TEST_PREFIX'])/'lib/libXm.so.9').resolve(strict=True)
 if len(mapped)!=1 or pathlib.Path(mapped[0]).resolve(strict=True)!=expected_library:raise RuntimeError('Unexpected toolkit mapping: '+repr(mapped))
 record['runtime_identity']={'executable':str(actual_executable),'executable_sha256':hashlib.sha256(actual_executable.read_bytes()).hexdigest(),'library':str(expected_library),'library_sha256':hashlib.sha256(expected_library.read_bytes()).hexdigest()}
 if shutil.which('dpkg-query'):
  packages=subprocess.run(['dpkg-query','-W','-f=${Package}\t${Version}\n','orca','speech-dispatcher','speech-dispatcher-espeak-ng','espeak-ng','libatspi2.0-0t64'],capture_output=True,text=True,env=env)
  record['debian_packages']=packages.stdout

 for _ in range(60):
  if snapshot(fixture)['connected']:break
  time.sleep(.1)
 else:raise RuntimeError('Fixture not connected')
 # Actual external D-Bus calls, independently of Orca's speech observations.
 import gi
 gi.require_version('Gio','2.0')
 from gi.repository import Gio,GLib
 connection=Gio.DBusConnection.new_for_address_sync(address,Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT|Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION,None,None)
 def object_path(node):
  return '/org/a11y/atspi/accessible/'+str(ids[node]['accessible'])
 def protocol(method,signature,args,node='editor',interface='Text'):
  parameters=GLib.Variant(signature,args) if signature else None
  result=connection.call_sync(ids['bus'],object_path(node),'org.a11y.atspi.'+interface,
      method,parameters,None,Gio.DBusCallFlags.NONE,8000,None).unpack()
  record.setdefault('protocol',[]).append({'node':node,'method':method,'args':args,'result':result})
  return result
 text_events=[]
 caret_events=[]
 value_events=[]
 window_events=[]
 def text_changed(_connection,_sender,path,_interface,_member,parameters,_data):
  detail,offset,length,payload,_properties=parameters.unpack()
  text_events.append((path,detail,offset,length,payload))
 def caret_moved(_connection,_sender,path,_interface,_member,parameters,_data):
  _detail,offset,_second,_payload,_properties=parameters.unpack()
  caret_events.append((path,offset))
 def prop_changed(_connection,_sender,path,_interface,_member,parameters,_data):
  detail,_first,_second,payload,_properties=parameters.unpack()
  if detail=='accessible-value':
   value_events.append((path,payload))
 def win_activated(_connection,_sender,path,_interface,_member,parameters,_data):
  _detail,_first,_second,payload,_properties=parameters.unpack()
  window_events.append((path,_member,payload))
 subscription=connection.signal_subscribe(ids['bus'],'org.a11y.atspi.Event.Object',
     'TextChanged',None,None,Gio.DBusSignalFlags.NONE,text_changed,None)
 caret_sub=connection.signal_subscribe(ids['bus'],'org.a11y.atspi.Event.Object',
     'TextCaretMoved',None,None,Gio.DBusSignalFlags.NONE,caret_moved,None)
 prop_sub=connection.signal_subscribe(ids['bus'],'org.a11y.atspi.Event.Object',
     'PropertyChange',None,None,Gio.DBusSignalFlags.NONE,prop_changed,None)
 win_sub=connection.signal_subscribe(ids['bus'],'org.a11y.atspi.Event.Window',
     'Activate',None,None,Gio.DBusSignalFlags.NONE,win_activated,None)
 context=GLib.MainContext.default()
 def drain_dbus():
  while context.pending():
   context.iteration(False)
 def take_text_events(node):
  drain_dbus()
  path=object_path(node)
  actual=[event[1:] for event in text_events if event[0]==path]
  record.setdefault('native_text_events',[]).append({'node':node,'events':actual})
  text_events.clear()
  return actual
 def take_caret_events(node):
  drain_dbus()
  path=object_path(node)
  actual=[event[1] for event in caret_events if event[0]==path]
  record.setdefault('native_caret_events',[]).append({'node':node,'carets':actual})
  caret_events.clear()
  return actual
 def take_value_events(node):
  drain_dbus()
  path=object_path(node)
  actual=[event[1] for event in value_events if event[0]==path]
  record.setdefault('native_value_events',[]).append({'node':node,'values':actual})
  value_events.clear()
  return actual
 def expect_text_events(node,expected):
  actual=take_text_events(node)
  assert actual==expected,(node,expected,actual)
 def value_prop(node,prop_name):
  return connection.call_sync(ids['bus'],object_path(node),'org.freedesktop.DBus.Properties',
      'Get',GLib.Variant('(ss)',('org.a11y.atspi.Value',prop_name)),None,
      Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
 run(['xdotool','windowactivate','--sync',str(ids['shell'])]);time.sleep(2)
 offsets=[0]
 click('button');key('activate-button','space')
 key('tab-toggle','Tab');key('toggle-grid','space')
 click('title');key('title-end','End')
 drain_dbus();text_events.clear();caret_events.clear()
 step('type-title',['xdotool','type','--clearmodifiers',' report'])
 assert protocol('GetText','(ii)',(0,-1),node='title')==('Quarterly notes report',)
 assert bytes.fromhex(snapshot(fixture)['title']).decode()=='Quarterly notes report'
 title_events=take_text_events('title')
 title_offset=len('Quarterly notes')
 for detail,offset,length,payload in title_events:
  assert detail=='insert' and offset==title_offset and length==len(payload),title_events
  title_offset+=length
 assert ''.join(event[3] for event in title_events)==' report',title_events
 title_carets=take_caret_events('title')
 assert title_carets and title_carets[-1]==len('Quarterly notes report'),title_carets
 # Per-edit notifications on TextField: BackSpace, Home + forward Delete, and re-insert.
 key('title-backspace','BackSpace')
 expect_text_events('title',[('delete',21,1,'t')])
 assert take_caret_events('title')[-1]==21
 key('title-retype-t','t')
 expect_text_events('title',[('insert',21,1,'t')])
 assert take_caret_events('title')[-1]==22
 key('title-home','Home')
 assert take_caret_events('title')[-1]==0
 key('title-forward-delete','Delete')
 expect_text_events('title',[('delete',0,1,'Q')])
 key('title-reinsert-Q','shift+q')
 expect_text_events('title',[('insert',0,1,'Q')])
 assert protocol('GetText','(ii)',(0,-1),node='title')==('Quarterly notes report',)
 click('readonly')
 click('editor');key('editor-home','Home')
 drain_dbus();text_events.clear();caret_events.clear()
 key('editor-select','shift+Right')
 assert protocol('GetNSelections','()',())==(1,)
 assert protocol('GetSelection','(i)',(0,))==(0,1)
 key('editor-replace','x')
 assert protocol('GetText','(ii)',(0,-1))==('xello é 中 🙂',)
 expect_text_events('editor',[('delete',0,1,'H'),('insert',0,1,'x')])
 assert take_caret_events('editor')[-1]==1
 key('editor-delete','BackSpace')
 assert protocol('GetText','(ii)',(0,-1))==('ello é 中 🙂',)
 expect_text_events('editor',[('delete',0,1,'x')])
 assert take_caret_events('editor')[-1]==0
 key('editor-insert','shift+h')
 assert protocol('GetText','(ii)',(0,-1))==('Hello é 中 🙂',)
 expect_text_events('editor',[('insert',0,1,'H')])
 assert take_caret_events('editor')[-1]==1
 key('editor-forward-delete','Delete')
 assert protocol('GetText','(ii)',(0,-1))==('Hllo é 中 🙂',)
 expect_text_events('editor',[('delete',1,1,'e')])
 key('editor-reinsert-e','e')
 assert protocol('GetText','(ii)',(0,-1))==('Hello é 中 🙂',)
 expect_text_events('editor',[('insert',1,1,'e')])
 key('editor-end','End')
 drain_dbus();text_events.clear();caret_events.clear()
 key('editor-select-emoji','shift+Left')
 key('editor-delete-emoji','BackSpace')
 expect_text_events('editor',[('delete',11,1,'🙂')])
 assert protocol('GetText','(ii)',(0,-1))==('Hello é 中 ',)
 click('list')
 assert snapshot(fixture)['list_selection']==1
 key('list-next','Down')
 assert snapshot(fixture)['list_selection']==2
 selected,=protocol('GetSelectedChild','(i)',(0,),node='list',interface='Selection')
 name=connection.call_sync(selected[0],selected[1],'org.freedesktop.DBus.Properties',
     'Get',GLib.Variant('(ss)',('org.a11y.atspi.Accessible','Name')),None,
     Gio.DBusCallFlags.NONE,8000,None).unpack()
 assert name==('Beta',),name
 click('disclosure');key('disclosure-collapse','space');key('disclosure-expand','space')
 # ScrollBar continuous keyboard adjustments + Value D-Bus PropertyChange signals.
 click('scrollbar')
 drain_dbus();value_events.clear()
 sb_val=snapshot(fixture)['scroll']
 assert value_prop('scrollbar','CurrentValue')==float(sb_val),(sb_val,value_prop('scrollbar','CurrentValue'))
 key('scroll-right','Right')
 assert snapshot(fixture)['scroll']==sb_val+1
 assert value_prop('scrollbar','CurrentValue')==float(sb_val+1)
 assert float(sb_val+1) in take_value_events('scrollbar')
 key('scroll-page-down','ctrl+Right')
 assert snapshot(fixture)['scroll']==sb_val+11
 assert value_prop('scrollbar','CurrentValue')==float(sb_val+11)
 assert float(sb_val+11) in take_value_events('scrollbar')
 key('scroll-left','Left')
 assert snapshot(fixture)['scroll']==sb_val+10
 assert value_prop('scrollbar','CurrentValue')==float(sb_val+10)
 assert float(sb_val+10) in take_value_events('scrollbar')
 # MenuBar pulldown menu journey.
 click('file')
 key('menu-next','Down')
 key('menu-dismiss','Escape')
 before_menu=snapshot(fixture)['activations']
 click('file')
 key('menu-next-again','Down')
 key('menu-activate','Return')
 assert snapshot(fixture)['activations']==before_menu+1
 # PopupMenu journey: right-click to post, navigate, Escape dismiss, repost, Return activate.
 popup_role=connection.call_sync(ids['bus'],object_path('popup_menu'),'org.a11y.atspi.Accessible',
     'GetRole',None,None,Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
 assert popup_role==33,popup_role
 wid_pop=ids['popup_trigger']['window']
 step('popup-open-dismiss',['xdotool','mousemove','--window',str(wid_pop),'20','12','click','3'])
 key('popup-nav-dismiss','Down')
 key('popup-escape','Escape')
 before_popup=snapshot(fixture)['popup_activations']
 step('popup-open-activate',['xdotool','mousemove','--window',str(wid_pop),'20','12','click','3'])
 key('popup-nav-1','Down')
 key('popup-nav-2','Down')
 key('popup-activate','Return')
 assert snapshot(fixture)['popup_activations']==before_popup+1
 # Modal Dialog journey: open via keyboard traversal and activation so Orca's
 # mouse-button handler cannot race window:activate and silently pre-adopt the
 # dialog before the activation event is dequeued.
 for idx in range(10):
  if snapshot(fixture)['focus']=='Open dialog':break
  key(f'tab-to-dialog-{idx}','Tab')
 assert snapshot(fixture)['focus']=='Open dialog',snapshot(fixture)
 drain_dbus();window_events.clear()
 before_dialog=snapshot(fixture)['dialog_confirmations']
 key('dialog-open','space')
 assert snapshot(fixture)['dialog_managed'] is True
 dialog_role=connection.call_sync(ids['bus'],object_path('dialog_shell'),'org.a11y.atspi.Accessible',
     'GetRole',None,None,Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
 assert dialog_role==16,dialog_role
 dialog_name=connection.call_sync(ids['bus'],object_path('dialog_shell'),'org.freedesktop.DBus.Properties',
     'Get',GLib.Variant('(ss)',('org.a11y.atspi.Accessible','Name')),None,
     Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
 assert dialog_name=='Confirm archive',dialog_name
 dialog_states=connection.call_sync(ids['bus'],object_path('dialog_shell'),'org.a11y.atspi.Accessible',
     'GetState',None,None,Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
 assert dialog_states[0] & (1 << 16),dialog_states
 drain_dbus()
 record['dialog_window_events']=list(window_events)
 assert any(ev[0]==object_path('dialog_shell') and ev[2]=='Confirm archive' for ev in window_events),window_events
 key('dialog-confirm','Return')
 assert snapshot(fixture)['dialog_confirmations']==before_dialog+1
 assert snapshot(fixture)['dialog_managed'] is False
 connection.signal_unsubscribe(subscription)
 connection.signal_unsubscribe(caret_sub)
 connection.signal_unsubscribe(prop_sub)
 connection.signal_unsubscribe(win_sub)
 record['native_menu_list_editing_passed']=True
 time.sleep(1)
 record['final_snapshot']=snapshot(fixture)
 fixture.stdin.write('set-boundary\n');fixture.stdin.flush();read(fixture)
 expected=[(2,0,('😀',2,3)),(5,0,('́',5,6)),(4,1,('é',4,6)),(9,4,('Aé😀 é. 中\r\n',0,11)),(11,3,('Next.\n',11,17)),(17,3,('',17,17))]
 for offset,granularity,result in expected:
  assert protocol('GetStringAtOffset','(iu)',(offset,granularity))==result
 assert protocol('GetTextAtOffset','(iu)',(9,6))==('\r\nNext.',9,16)
 cache=connection.call_sync(ids['bus'],'/org/a11y/atspi/cache','org.a11y.atspi.Cache','GetItems',None,None,Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
 record['cache_count']=len(cache)
 assert len(cache)>10 and any(x[0][1].endswith('/'+str(ids['editor']['accessible'])) for x in cache)
 indexed={tuple(item[0]):item for item in cache}
 assert len(indexed)==len(cache), 'duplicate Cache identities'
 for item in cache:
  ref=tuple(item[0])
  children=connection.call_sync(ref[0],ref[1],'org.a11y.atspi.Accessible','GetChildren',None,None,Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
  role=connection.call_sync(ref[0],ref[1],'org.a11y.atspi.Accessible','GetRole',None,None,Gio.DBusCallFlags.NONE,8000,None).unpack()[0]
  assert role==item[7] and len(children)==item[4], 'Cache role/children disagree with live interfaces'
  for position,child in enumerate(children):
   cached=indexed[tuple(child)]
   assert tuple(cached[2])==ref and cached[3]==position, 'Cache parent/index disagree with live tree'

 record['boundary_cache_protocol_passed']=True

 record['orchestration_completed']=True
finally:
 if 'orca' in globals():stop(orca)
 if 'fixture' in globals() and fixture.poll() is None:
  fixture.stdin.write('quit\n');fixture.stdin.flush()
  try:fixture.wait(timeout=3)
  except subprocess.TimeoutExpired:stop(fixture)
 for p in reversed(processes):
  if p.poll() is None:stop(p)
 debug=(root/'orca.debug').read_text(errors='replace') if (root/'orca.debug').exists() else ''
 record['utterances']=[line for line in debug.splitlines() if 'SPEECH OUTPUT:' in line or 'SPEECH DISPATCHER: Speaking' in line]
 record['errors']=[line for line in debug.splitlines() if any(x in line for x in ('Traceback','ERROR:','CRITICAL','Exception'))]
 outputs=[line.split('SPEECH OUTPUT:',1)[1].split(' {',1)[0].strip(" '\"")
          for line in record['utterances'] if 'SPEECH OUTPUT:' in line]
 speech=' '.join(line.strip('.!? ') for line in outputs).casefold()
 expected=[('Apply changes button',('Apply changes button','Apply changes push button')),
           'Show grid check box','checked','Document title text',
           'Quarterly notes report','Read only status read only text','Ready',
           'Document editor text','Hello é 中 🙂','selected','Document choices List with 3 items',
           'Alpha','Beta','fileMenu menu','Open document','expanded','collapsed',
           'Zoom level horizontal scroll bar','contextMenu menu','Copy item','Rename item',
           'Confirm archive dialog','Archive the current document']
 record['required_utterances']={
     (item[0] if isinstance(item,tuple) else item): any(
         phrase.casefold() in speech
         for phrase in (item[1] if isinstance(item,tuple) else (item,))
     )
     for item in expected
 }
 record['synthesis_connected']=any('SPEECH DISPATCHER: Speaking' in line for line in record['utterances'])
 record['unaccepted_scope']=['complete List/Menu semantics across desktop/application shells',
     'other screen readers beyond Orca/eSpeak-NG','character geometry','human screen-reader usability',
     'full application integration']

 pcm=root/'speech.raw'
 record.update(ended_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),seconds=time.monotonic()-began,pcm_bytes=pcm.stat().st_size if pcm.exists() else 0,pcm_sha256=hashlib.sha256(pcm.read_bytes()).hexdigest() if pcm.exists() else None,process_exits=[{'pid':p.pid,'exit':p.poll()} for p in processes])
 record['native_journeys_passed']=bool(
     record['orchestration_completed'] and record.get('boundary_cache_protocol_passed')
     and record.get('native_menu_list_editing_passed') and record['synthesis_connected']
     and record['pcm_bytes']>0 and not record['errors']
     and all(record['required_utterances'].values()))
 (root/'receipt.json').write_text(json.dumps(record,ensure_ascii=False,indent=2)+'\n')
 print(json.dumps({'native_journeys_passed':record['native_journeys_passed'],
     'utterances':len(record['utterances']),'pcm_bytes':record['pcm_bytes'],
     'errors':record['errors'][-8:]},indent=2))

if not record['native_journeys_passed']:raise SystemExit(1)
