"""Inspect a finished deb without installing it. Uses dpkg-deb and Python 3."""
import hashlib
import io
import pathlib
import plistlib
import struct
import subprocess
import sys
import tarfile

deb = pathlib.Path(sys.argv[1])
name = deb.name.split('-')[0]
if not __debug__:
    raise RuntimeError("Run with Python assertions enabled.")
assert name in ('NoMultitaskingDots','ReynardDefaultLite','NoSplit')
base = './var/jb/Library/MobileSubstrate/DynamicLibraries/' + name

def read_tar(option):
    raw = subprocess.check_output(['dpkg-deb', option, deb])
    with tarfile.open(fileobj=io.BytesIO(raw)) as archive:
        files = {}
        for item in archive:
            assert item.uid == item.gid == 0 and (item.isdir() or item.isfile())
            if item.isfile():
                assert item.name not in files
                files[item.name] = archive.extractfile(item).read()
        return files

control = read_tar('--ctrl-tarfile')
assert set(control) == {'./control'}
metadata = control['./control'].decode()
assert 'Architecture: iphoneos-arm64\n' in metadata
assert 'permaflex' not in next(s for s in metadata.splitlines() if s.startswith('Depends:')).lower()
if name == 'NoSplit':
    assert 'Package: local.ipad.nosplit\n' in metadata
    assert 'Depends: firmware (>= 15.2), firmware (<< 15.2.1), ellekit | mobilesubstrate\n' in metadata
    assert 'Conflicts: local.ipad.nomultitaskingdots, local.ipad.permaflex.nomultitaskingdots\n' in metadata
    ver = next(s for s in metadata.splitlines() if s.startswith('Version: ')).split()[1]
    assert deb.name == f'NoSplit-{ver}.deb'
data = read_tar('--fsys-tarfile')
assert set(data) == {base+'.plist', base+'.dylib'}
assert plistlib.loads(data[base+'.plist']) == {'Filter': {'Bundles': ['com.apple.springboard']}}
print('PASS rootless package contents and SpringBoard filter')
buf = data[base+'.dylib']
assert struct.unpack_from('>II',buf) == (0xcafebabe,2)
seen = set()
for i in range(2):
    cpu,sub,offset,length,align = struct.unpack_from('>5I',buf,8+20*i)
    assert cpu == 0x100000c and align >= 14 and offset % (1 << align) == 0
    binary = buf[offset:offset+length]
    magic,cpu2,sub2,kind,commands = struct.unpack_from('<5I',binary)
    assert (magic,cpu2,sub2,kind) == (0xfeedfacf,cpu,sub,6)
    seen.add(sub)
    label = {0:'arm64',0x80000002:'arm64e'}[sub]
    libs = []
    version = sig = None
    pos = 32
    for _ in range(commands):
        cmd,size = struct.unpack_from('<2I',binary,pos)
        if cmd == 0x32:
            version = struct.unpack_from('<3I',binary,pos+8)
        elif cmd == 0xc:
            start = pos + struct.unpack_from('<I',binary,pos+8)[0]
            libs.append(binary[start:pos+size].split(b'\0')[0].decode())
        elif cmd == 0x1d:
            start,count = struct.unpack_from('<II',binary,pos+8)
            sig = binary[start:start+count]
        pos += size
    minimum = 0xf0200 if name == 'NoSplit' else 0xf0000
    assert version == (2,minimum,0xf0200) and b'__init_offsets' in binary
    assert sorted(libs) == ['/usr/lib/libSystem.B.dylib','/usr/lib/libobjc.A.dylib']
    if name == 'NoSplit':
        required = [b'SBMainWorkspace', b'isMedusaEnabled',
                    b'SBFluidSwitcherViewController', b'displayItemSupportsMedusa:',
                    b'SBFluidSwitcherGestureManager', b'_shouldBeginFloatingApplicationPresentGesture:',
                    b'_shouldSplitViewApplicationUnpinGesture:receiveTouch:',
                    b'19C56', b'hw.machine', b'kern.osversion', b'SpringBoard',
                    b'NoSplit.log', b'NoSplit.previous.log', b'/var/mobile/Library/Logs/NoSplit',
                    b'B16@0:8', b'B24@0:8@16', b'B32@0:8@16@24']
        for token in (b'SBMedusaEnabled', b'medusaCapabilities', b'isMultitaskingAllowed',
                      b'modifyApplicationContext:', b'canHandleSession:', b'com.minh-ton',
                      b'setAlpha:', b'didMoveToWindow', b'UIApplicationSupportsMultipleScenes',
                      b'safeAreaInsets', b'_calculatePresence', b'_pointerHitTestBlockingView'):
            assert token not in binary, token
        if ver == '0.2.0':
            required.extend([b'SBHomeGrabberView', b'_newPillView', b'MTLumaDodgePillView',
                             b'UIView', b'setHidden:', b'@16@0:8', b'v20@0:8B16', b'guided-access'])
            assert b'v=0.2.0 schema=2' in binary and b'home_hidden=' in binary
        else:
            assert ver == '0.1.0' and b'setHidden:' not in binary
        # No Foundation, generic messaging, network, task or preference APIs.
        expected = set('''___error ___stack_chk_fail ___stack_chk_guard __dispatch_main_q
            _class_getInstanceMethod _class_getSuperclass _close _dispatch_after_f
            _dispatch_async_f _dispatch_queue_create _dispatch_time _dladdr _fstat
            _fstatat _geteuid _getpid _getprogname _method_getImplementation
            _method_getTypeEncoding _method_setImplementation _mkdir _objc_lookUpClass
            _open _openat _pthread_main_np _renameat _sel_registerName _snprintf
            _sysctlbyname _syslog _time _write dyld_stub_binder'''.split())
        if ver == '0.2.0':
            expected.add('_object_getClass')
        actual = set(subprocess.check_output(['llvm-nm', '--arch=' + label, '-u', '-'],
                                              input=buf).decode().split())
        assert actual == expected, (actual - expected, expected - actual)
    elif name=='NoMultitaskingDots':
        required=[b'_SBTopAffordanceView', b'SBTopAffordanceDotsView', b'didMoveToWindow',
                  b'setHidden:', b'window', b'_shouldSplitViewApplicationUnpinGesture:receiveTouch:']
    else:
        required=[b'FBSystemServiceOpenApplicationRequest', b'setOptions:', b'__PayloadURL',
                  b'com.minh-ton.Reynard', b'com.apple.mobilesafari']
    assert b'NSUserDefaults' not in binary and b'initWithSuiteName:' not in binary
    for text in required:
        assert text+b'\0' in binary
    assert b'hitTest:withEvent:' not in binary and b'setUserInteractionEnabled:' not in binary
    # Check embedded SHA-256 page hashes for accidental packaging damage.
    assert sig and struct.unpack_from('>I',sig)[0] == 0xfade0cc0
    num = struct.unpack_from('>I',sig,8)[0]
    entries = dict(struct.unpack_from('>II',sig,12+8*j) for j in range(num))
    directory = sig[entries[0]:]
    assert struct.unpack_from('>I',directory)[0] == 0xfade0c02
    hashes,_,_,pages,limit = struct.unpack_from('>5I',directory,16)
    assert directory[36:38] == bytes([32,2])
    step = 1 << directory[39]
    assert pages == (limit+step-1)//step and limit > 0
    for j in range(pages):
        page = binary[j*step:min((j+1)*step,limit)]
        assert hashlib.sha256(page).digest() == directory[hashes+32*j:hashes+32*(j+1)]
    print(f'PASS {label} iOS 15.{(minimum >> 8) & 255} minimum, constructor, imports, {pages} signed pages')
assert seen == {0, 0x80000002}
print('SHA-256', hashlib.sha256(deb.read_bytes()).hexdigest(), deb.name)
