#!/usr/bin/env python3
"""Build shared/platform_replacements.tsv: every function of the 3DS system layer (the SDK, the service
calls and the kernel calls) that the decompiled game reaches, with its area, how many calls come from game
code, and what our platform layer puts in its place.  docs/platform-replacements.md explains the columns.

    python3 tools/replacement_list.py [--analysis DIR] [--code-bin FILE] [--out FILE]

Inputs: docs/port-inventory.tsv (the sdk/system rows), shared/sdk_areas.tsv (albw-native's areas: labelling
evidence only), analysis-output/edges.txt (call edges) and functions.tsv (function starts), and the player's own
code.bin, read only to find which functions contain a kernel-call instruction (svc) and which service-name
strings the game holds.  The output holds addresses, sizes, names and counts only, no game bytes.
"""
import argparse
import bisect
import collections
import json
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser()
ap.add_argument("--analysis", default=os.path.join(ROOT, "analysis-output"))
ap.add_argument("--code-bin", default=os.path.join(ROOT, "code.bin"))
ap.add_argument("--out", default=os.path.join(ROOT, "shared", "platform_replacements.tsv"))
args = ap.parse_args()
R = args.analysis.rstrip("/") + "/"
BASE = 0x100000

# ---- which functions hold a kernel call (svc), and the ids of the IPC commands they send ----
d = open(args.code_bin, "rb").read()
fn = [(int(l.split("\t")[0], 16), int(l.split("\t")[1])) for l in open(R + "functions.tsv")]
svc = {}
for a, sz in fn:
    sv = set(); hd = set()
    for off in range(a - BASE, a - BASE + sz - 3, 4):
        w = struct.unpack_from("<I", d, off)[0]
        if (w >> 24) == 0xEF and (w & 0xFFFFFF) <= 0x7D:
            sv.add(w & 0xFFFFFF)
        if (w & 0x0F7F0000) == 0x051F0000:   # ldr rX, [pc, #imm]: a literal-pool word
            imm = w & 0xFFF
            p = BASE + off + 8 + (imm if (w >> 23) & 1 else -imm)
            if BASE <= p < BASE + len(d) - 3:
                v = struct.unpack_from("<I", d, p - BASE)[0]
                if 0x00010000 <= v <= 0x00FF0FFF and (v & 0xF000) == 0 and ((v >> 6) & 0x3F) <= 0x3F:
                    hd.add(v)
    if sv:
        svc[str(a)] = dict(svc=sorted(sv), hdr=sorted(hd))
inv={}
for l in open(os.path.join(ROOT,'docs','port-inventory.tsv')).read().splitlines()[1:]:
    p=l.split('\t'); inv[int(p[0],16)]=p
sdkarea={}
for l in open(os.path.join(ROOT,'shared','sdk_areas.tsv')):
    if l.startswith('#'): continue
    p=l.split(); sdkarea[int(p[0],16)]=(p[1],p[2])
GROUP={'snd/dsp','os-memory/heap','crt/libc','other/unknown'}
AREA_FIX={0x0010AC24:'err',0x001022F4:'os-memory/heap',0x0010EE40:'os-memory/heap'}
S={a for a,p in inv.items() if p[4]=='sdk/system'}
S|={a for a,(ar,c) in sdkarea.items() if ar in GROUP and a in inv}
ORIG=set(S)
S|={int(a) for a,v in svc.items() if v['svc'] and int(a) in inv}
callers=collections.defaultdict(set); calls=collections.defaultdict(set); drefs=collections.defaultdict(set); sites=collections.Counter(); dsites=collections.Counter()
for l in open(R+'edges.txt'):
    a,b,k=l.split()
    if a.startswith('@'): drefs[int(b,16)].add(int(a[1:],16)); continue
    a=int(a,16);b=int(b,16)
    if k=='C': callers[b].add(a); calls[a].add(b); sites[(a,b)]+=1
    elif k=='D': drefs[b].add(a); dsites[(a,b)]+=1
STR={'ptm:u':'ptm','hid:USER':'hid','ndm:u':'ndm','APT:U':'apt','APT:S':'apt','cfg:u':'cfg','cfg:s':'cfg','cfg:i':'cfg','err:f':'err','fs:USER':'fs','$coin':'ptm/play-coins','cecd:u':'cecd','cecd:s':'cecd','dsp::DSP':'snd/dsp','gsp::Gpu':'gsp/graphics','srv:':'srv'}
area={};basis={}
for a in S:
    if a in AREA_FIX: area[a]=AREA_FIX[a]; basis[a]='fixed-by-reading'; continue
    if a in sdkarea and sdkarea[a][0] not in ('other/unknown','game'):
        area[a]=sdkarea[a][0]; basis[a]='label-'+sdkarea[a][1]
for a in sorted(S):
    if a in area: continue
    ev=inv[a][5]
    m=re.match(r'string: (\S+) \(',ev)
    if m and m.group(1) in STR: area[a]=STR[m.group(1)]; basis[a]='string'; continue
    m=re.search(r'between ([0-9A-F]{8}) and ([0-9A-F]{8})',ev)
    if m:
        lo,hi=int(m.group(1),16),int(m.group(2),16)
        for x,w in((lo,'sandwich'),(hi,'sandwich')):
            if x in area or (x in sdkarea and sdkarea[x][0] not in('other/unknown','game')):
                area[a]=area.get(x) or sdkarea[x][0]; basis[a]=w; break
        if a in area: continue
def svcarea(sv):
    x=set(sv)
    if x<= {40}: return 'time'
    if x & {8,9,10,11,19,20,23,24,25,33,34,35,36,37,39,55}: return 'os-threads/sync'
    if x & {1,30,31,32,56,58}: return 'os-memory/heap'
    return None
for a in sorted(S):
    if a in area: continue
    sv=svc.get(str(a),{}).get('svc',[])
    ar=svcarea(sv) if sv and 50 not in sv else None
    if ar: area[a]=ar; basis[a]='svc'
lab=sorted(x for x in area)
import bisect
for a in sorted(S):
    if a in area: continue
    i=bisect.bisect_left(lab,a)
    cand=[]
    if i>0 and a-lab[i-1]<=0x300: cand.append((a-lab[i-1],lab[i-1]))
    if i<len(lab) and lab[i]-a<=0x300: cand.append((lab[i]-a,lab[i]))
    if cand:
        cand.sort(); area[a]=area[cand[0][1]]; basis[a]='nearest-address'
# propagate from callers/callees, a few rounds
for _ in range(4):
    for a in sorted(S):
        if a in area: continue
        votes=collections.Counter(area[c] for c in list(callers[a])+list(calls[a]) if c in area)
        if votes:
            area[a]=votes.most_common(1)[0][0]; basis[a]='neighbor-calls'
for a in S:
    if a not in area or area[a] in ('math','framework','gfx-middleware'): area[a]='unclassified'; basis[a]='none'
# IPC service guess from command id when area is unclassified/fs
AREA_DESC={
 'os-threads/sync':'thread, lock or kernel-object call','time':'tick or time call','os-memory/heap':'heap or memory-block call',
 'crt/libc':'C-library or compiler-runtime routine','fs':'file-system call (nn::fs)','hid':'input reader (buttons, touch, motion)',
 'apt':'applet-manager call (foreground, home button, sleep)','cfg':'system-settings call','ptm':'power or pedometer service call',
 'ptm/play-coins':'Play Coins storage call','ndm':'network-daemon call','cecd':'StreetPass-service call','err':'fatal-error service call',
 'srv':'service-manager call','snd/dsp':'sound-engine call (nn::snd, DSP)','gsp/graphics':'GPU or display call (GSP, nngx command lists)',
 'system-other':'other system-layer call (mostly StreetPass-related)','unclassified':'system-layer function'}
AREA_REPL={
 'os-threads/sync':('stdlib','C++ standard threads, mutexes, condition variables and atomics, plus our own one-thread-per-core scheduling rule (see the area note)'),
 'time':('stdlib','std::chrono steady clock scaled to the 3DS tick rate of 268,111,856 per second'),
 'os-memory/heap':('keep','sead heap code is plain C++ and stays decompiled; it runs on the host memory block handed out where the device-memory functions are replaced'),
 'crt/libc':('stdlib','the C library, or the compiler runtime, for the same operation'),
 'fs':('own','our file layer over the C library: RomFS bytes read from the player\'s own dump, saves in a per-user folder'),
 'hid':('SDL3','SDL3 gamepad, keyboard and mouse or touch events, filled into the reader structures'),
 'apt':('standin','answers as a foreground application: no home menu, no sleep, no other applets; the window\'s close request is the quit signal'),
 'cfg':('own','fixed settings from our config file (language, region, user name defaults)'),
 'ptm':('standin','pedometer and play-history not available; power and battery answered as a console on mains'),
 'ptm/play-coins':('own','Play Coins from play time, per decision #802 (start 10, +1 per 3 minutes of play, cap 300)'),
 'ndm':('standin','network daemon not available: suspend and resume requests answered as accepted, nothing sent'),
 'cecd':('standin','StreetPass not available: the stand-in reports no messages; built-in Shadow Links arrive through our own code per decision #806'),
 'err':('own','log the error code, show a message and exit'),
 'srv':('removed','there is nothing to connect to: a service request always succeeds with a placeholder handle'),
 'snd/dsp':('own','our software voice mixer (voices, ADPCM decode, effects) behind SDL3 audio output'),
 'gsp/graphics':('own','our renderer behind an SDL3 window and its vsync; command-list and display-transfer calls become renderer calls'),
 'system-other':('standin','reports not available (StreetPass and similar); each function confirmed when the area is ported'),
 'unclassified':('undecided','no area could be assigned: read the function before deciding')}
KEEP_CPU=('pure computation helper of the sound library: stays decompiled')
OVER={0x0010AC24:('own','log the fatal error code, show a message and exit'),
 0x001139F8:('own','identity: a PC pointer is its own "physical" address, because physical addresses only land in GPU words that our renderer never reads'),
 0x00102130:('own','mount names map to our file layer folders (RomFS, save data, extra data)')}
DESC={}
def d(addrs,text):
    for a in addrs.split(): DESC[int(a,16)]=text
d('00103C80','CreateThread wrapper: starts a thread with entry, argument, stack, priority and core')
d('0010998C','ExitThread wrapper: ends the calling thread')
d('00106394','SleepThread wrapper: sleep for n nanoseconds; 0 only yields')
d('0010F228','GetThreadPriority wrapper')
d('0010EAE8','GetThreadId wrapper')
d('00115EF8','CreateMutex wrapper')
d('00103C68','CreateEvent wrapper')
d('00101DE8','CreateAddressArbiter wrapper')
d('0010BE9C','ArbitrateAddress wrapper: wait or wake on a memory word (the kernel half of the light locks)')
d('00115ED4','CloseHandle wrapper')
d('0010639C','WaitSynchronizationN wrapper: wait on several kernel objects with a timeout')
d('00115F10','DuplicateHandle wrapper')
d('00115F28','GetSystemTick wrapper: 64-bit tick counter at 268,111,856 per second')
d('0010D0EC','Break wrapper: stop the program with a fatal error')
d('00104248','nn::os::Thread start: copies the start block onto the thread stack and calls CreateThread')
d('0010C180','nn::os::Thread join: wait until a thread has finished')
d('00104338','nn::os::Thread sleep')
d('00106348','busy-wait delay loop')
d('00106314','per-thread floating-point unit setup')
d('0010BFD4 0010BFFC','CriticalSection lock-word acquire (atomic exchange loop)')
d('0010A938','CriticalSection lock-word release')
d('003CD764','CriticalSection try-lock')
d('0010C0C0 0010C0B8','CriticalSection enter (recursive)')
d('0010C160 0010EEE0','CriticalSection leave')
d('003CD8E8 003CD8E0','CriticalSection try-enter')
d('0010818C 0010DEB0','CriticalSection or lock-word initializer')
d('00104164','LightEvent initialize')
d('001080D4 001080CC','LightEvent signal')
d('0010A7BC','LightEvent wait')
d('0010A884','LightEvent try-wait')
d('0010A8D4','LightEvent clear')
d('003CD7B4','LightSemaphore acquire')
d('003CD868','LightSemaphore release')
d('0010A98C','system Result check: stops the program on a failed result')
d('0010C1B8','panic: ends in the Break call')
d('0010E294 0010EDBC','thread-local slot get and set')
d('0010DA24','Tick constructor: captures the current system tick')
d('005808BC','elapsed ticks since the start')
d('0049AD40','captures the system tick into an object field')
d('0049BCF4','sleep for a tick span')
d('00100DA4','SetHeapSize: commits application heap memory at the fixed start of the heap region (ControlMemory)')
d('00101DC4','ControlMemory wrapper (two callers)')
d('001022F4','GetDeviceMemorySize')
d('00102304','SetDeviceMemorySize')
d('0010EE40','GetDeviceMemoryAddress')
d('00102290 001022A0','memory-size queries used when sizing device memory')
d('0010BAB4','operator new via the current heap')
d('0010CEE0','operator new with heap and alignment')
d('0010BA78','operator new[] via the current heap')
d('0010983C','sead heap: set current heap')
d('001139F8','virtual-to-physical address translation for GPU use')
d('0010AC24','ThrowFatalErr (err:f): reports a fatal error code')
d('00102130','mount or unmount a file system by name')
d('003C8BD8','file or directory object close and finalize')
d('003C9DCC','file write loop')
d('003C7D28','build a UTF-16 path and open or create a file')
d('003C8184','file read through a cached buffer')
d('0010DC6C','RomFS: reads the level-3 header at the start of the opened archive file')
d('0010F240','RomFS: builds the archive object on top of a file object')
d('003D5684','Pad and Touch reader constructor')
d('003D566C','accelerometer calibration and conversion')
d('003D52C4','Accelerometer reader constructor')
d('00102A2C','set an applet flag')
d('0010585C','get the applet flag byte')
d('00104A80','get the applet state byte')
d('0010173C','set the sleep and home-button policy flag')
d('003E22D4 003E22CC','cfg initialize and read settings')
d('003D25A0','cfg: get the console region')
d('003D252C','cfg: parental-controls flag')
d('003CE91C','StreetPass (cecd) message-box access')
d('003D2210','cecd and word-filter object constructor')
d('003CEBD8','cecd: make a message id')
d('003D213C','cecd: get size fields')
d('00102470 001023F8','reads a kernel configuration-page setting; on a retail console returns 0')
d('003CC1E4','GPU command buffer: pad to 16-byte alignment')
d('003CC230','GPU command buffer: write a split command-list jump')
d('003E3F00','GSP: lock the GX command critical section')
d('0010BB14','nngx: end of video memory')
d('003CDED0 003CDF08 003CE480','refers to the coin-data string (Play Coins); exact role not read')
d('003CE6EC','creates the Play Coins file in shared extra data, tolerating already-exists')
# snd (USA addresses; roles from the public nn::snd API shape)
d('003DE268','nn::snd initialize')
d('003DBB7C','nn::snd library initialize')
d('003DD770','set master volume')
d('003DE120','get sound output mode')
d('003DE188','set aux return volume')
d('003DE198 003DD48C 003DD77C','register, get and clear aux callback')
d('003DBC38','clear effect on a bus')
d('003E0B00 003E0B14','set delay or reverb effect on a bus')
d('003DFF78 003E0828','delay and reverb SetParameters')
d('003DB6DC','allocate a voice')
d('003E0AF0','free a voice')
d('003E16D4','voice set state: play, stop, pause')
d('003E14A0','voice append wave buffer')
d('003E11D0','voice set ADPCM parameters')
d('003E1224 003E145C 003E147C','voice set sample rate, channel count, sample format')
d('003E15CC','voice set interpolation type')
d('003DE404','voice set priority')
d('003E176C 003DE4E4','voice set volume, set pitch')
d('003E0C30','voice set mix parameters')
d('003E11F0 003DE458','voice mono filter on, cut-off')
d('003DE438 003E1634','voice biquad filter on, coefficients')
d('003DDB68','start the sound thread')
d('003DD088','stop and join the sound thread')
d('003D2810','dsp::DSP service session open')
for _a in '003DD64C 003DE244 003DBB54 003DC2BC 003E00A8 003E099C'.split(): OVER[int(_a,16)]=('keep',KEEP_CPU)

SVCN={1:'ControlMemory',3:'ExitProcess',8:'CreateThread',9:'ExitThread',10:'SleepThread',11:'GetThreadPriority',19:'CreateMutex',20:'ReleaseMutex',23:'CreateEvent',24:'SignalEvent',25:'ClearEvent',30:'CreateMemoryBlock',31:'MapMemoryBlock',32:'UnmapMemoryBlock',33:'CreateAddressArbiter',34:'ArbitrateAddress',35:'CloseHandle',36:'WaitSynchronization1',37:'WaitSynchronizationN',39:'DuplicateHandle',40:'GetSystemTick',45:'ConnectToPort',50:'SendSyncRequest',53:'GetProcessId',55:'GetThreadId',56:'GetResourceLimit',58:'GetResourceLimitCurrentValues',60:'Break'}
# (the tables below)
def repl(a,ar):
    if a in OVER: return OVER[a]
    return AREA_REPL.get(ar,AREA_REPL['unclassified'])
rows=[]
for a in sorted(S):
    p=inv[a]; sv=svc.get(str(a),{})
    ext=sorted(c for c in callers[a] if c not in S)
    internal=sorted(c for c in callers[a] if c in S)
    refs=sorted(c for c in drefs[a] if c not in S)
    nsites=sum(sites[(c,a)] for c in ext)
    bnd='yes' if (ext or refs) else 'no'
    svcs=','.join(SVCN.get(x,'svc%#x'%x) for x in sv.get('svc',[]))
    hdr=sv.get('hdr',[])
    ipc=','.join('%04X'%(h>>16) for h in hdr[:4])
    ar=area[a]
    if a in DESC: desc=DESC[a]
    else:
        parts=[]
        if svcs: parts.append('contains svc '+svcs)
        if ipc and 'SendSyncRequest' in svcs: parts.append('IPC command id %s'%ipc)
        base=AREA_DESC.get(ar,'system-layer function')
        desc=(base+('; '+'; '.join(parts) if parts else ''))+' (role from area only)'
    kind,detail=repl(a,ar)
    conf='high' if basis[a] in ('label-high','label-medium') or (sv.get('svc') and 'SendSyncRequest' in svcs) or a in DESC else 'low'
    kindfn='sdk' if a in ORIG else ('game-inline-svc' if (a>=0x00190000 and not (0x003C0000<=a<0x003E6000) and not (0x00100000<=a<0x00120000)) else 'sdk-svc')
    kindfn='sdk' if a in ORIG else ('game-inline-svc' if (a>=0x00190000 and not (0x003C0000<=a<0x003E6000)) else 'sdk-svc')
    if kindfn=='game-inline-svc':
        kind,detail='keep','game or engine code that makes a kernel call inline: stays decompiled, the inline call is rewritten to our '+('time' if ar=='time' else 'thread and sync')+' function'
        desc='game or engine function with an inline svc ('+svcs+')'
    rows.append([ '%08X'%a,p[1],kindfn,ar,basis[a],conf,len(ext),nsites,len(refs),len(internal),bnd,svcs,ipc,desc,kind,detail])
hdrline=['address','size','layer','area','area_basis','confidence','game_callers','game_call_sites','game_data_refs','internal_callers','boundary','svc','ipc_ids','what_it_does','replaced_by','replacement']
with open(args.out,'w') as f:
    f.write('# One row per 3DS system-layer function (SDK, services, kernel calls) the decompiled game reaches. Built by tools/replacement_list.py from the inventory, shared/sdk_areas.tsv, the call edges and a scan for kernel-call instructions. Columns: see docs/platform-replacements.md.\n')
    f.write('\t'.join(hdrline)+'\n')
    for r in rows: f.write('\t'.join(str(x) for x in r)+'\n')
c=collections.Counter(); b=collections.Counter(); cs=collections.Counter(); bs=collections.Counter(); rk=collections.Counter()
for r in rows:
    c[r[3]]+=1
    if r[10]=='yes': b[r[3]]+=1; cs[r[3]]+=r[7]; rk[r[14]]+=1
    bs[r[4].split('-')[0]]+=1
print(len(rows),'boundary',sum(b.values()))
for k in sorted(c,key=lambda k:-c[k]): print(k,c[k],b[k],cs[k])
print(dict(bs)); print(dict(rk))
