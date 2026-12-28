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
assert name in ('NoMultitaskingDots','ReynardDefaultLite')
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
    assert version == (2,0xf0000,0xf0200) and b'__init_offsets' in binary
    assert sorted(libs) == ['/usr/lib/libSystem.B.dylib','/usr/lib/libobjc.A.dylib']
    if name=='NoMultitaskingDots':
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
    print(f'PASS {label} iOS 15.0 minimum, constructor, imports, {pages} signed pages')
assert seen == {0, 0x80000002}
print('SHA-256', hashlib.sha256(deb.read_bytes()).hexdigest(), deb.name)
