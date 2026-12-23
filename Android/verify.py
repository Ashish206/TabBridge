"""Check the actual APK payload, signer and program offline using OpenSSL."""
from pathlib import Path
import struct,hashlib,zipfile,io,zlib,tempfile,subprocess,re
from build import folder,xml,dex,urlPattern,resources
apk=(folder/'TabBridgeViewer.apk').read_bytes()
def n(data,i=0): return struct.unpack_from('<I',data,i)[0]
def read64(data,i=0): return struct.unpack_from('<Q',data,i)[0]
def nn(number): return struct.pack('<I',number)
def extract(data):
    while data:
        size=n(data)
        assert size<=len(data)-4
        yield data[4:4+size];data=data[4+size:]
def hash256(data):return hashlib.sha256(data).digest()
def ssl(*args,contents=None):
    return subprocess.run(['openssl',*args],input=contents,capture_output=True,check=True).stdout

end=apk[-22:];central=n(end,16)
assert apk[central:central+4]==b'PK\x01\x02'
assert apk[central-16:central]==b'APK Sig Block 42'
start=central-read64(apk,central-24)-8
assert read64(apk,start)==central-start-8
assert read64(apk,start+8)==central-start-40
assert n(apk,start+16)==0x7109871a
signers,=extract(apk[start+20:central-24])
signer,=extract(signers)
signed,signatures,key=extract(signer)
digests,certificates,attrs=extract(signed)
signature,=extract(signatures)
cert,=extract(certificates)
digest,=extract(digests)
assert n(signature)==n(digest)==0x103
expected,=extract(digest[4:])
rawsig,=extract(signature[4:])
parts=[apk[:start],apk[central:-22],end[:16]+nn(start)+end[20:]]
checks=[hash256(b'\xa5'+nn(len(part))+part) for part in parts]
assert expected==hash256(b'\x5a'+nn(3)+b''.join(checks))
with tempfile.TemporaryDirectory() as tmp:
    pub=Path(tmp)/'pub.pem'; sig=Path(tmp)/'sig.bin'
    pub.write_bytes(ssl('x509','-inform','DER','-pubkey','-noout',contents=cert))
    assert key==ssl('pkey','-pubin','-in',pub,'-outform','DER')
    sig.write_bytes(rawsig)
    assert b'Verified OK' in ssl('dgst','-sha256','-verify',pub,'-signature',sig,contents=signed)
print('APK v2 digest, public key and RSA signature verified.')
with zipfile.ZipFile(io.BytesIO(apk)) as z:
    assert z.testzip() is None
    photos=sorted(folder.glob('lesson*.png'))
    assert len(photos)==6
    for pic in photos: assert z.read('assets/'+pic.name)==pic.read_bytes()
    assert sorted(z.namelist())==sorted(['assets/'+pic.name for pic in photos]+['AndroidManifest.xml' ,'assets/Guide.txt','classes.dex','res/drawable/launcher.png','resources.arsc'])
    assert z.read('resources.arsc')==resources()
    r=z.getinfo('resources.arsc')
    assert r.compress_type==0 and (r.header_offset+30+len(r.filename)+len(r.extra))%4==0
    assert z.read('res/drawable/launcher.png')==(folder/'launcher.png').read_bytes()
    assert z.read('assets/Guide.txt')==(folder/'Guide.txt').read_bytes()
    assert b'\x08\x00\x00\x01\x00\x00\x01\x7f' in z.read('AndroidManifest.xml')
    manifest=z.read('AndroidManifest.xml')
    code=z.read('classes.dex')
    assert xml()==manifest
    for feature in ('android.intent.category.LEANBACK_LAUNCHER','android.hardware.touchscreen','android.software.leanback'):
        assert feature.encode('utf-16le') in manifest
    assert all(token in code for token in [b'Landroid/webkit/WebView;',b'Landroid/media/MediaCodec;',b'Landroid/opengl/EGL14;',b'Llocal/tabbridge/viewer/WifiSetup;',b'Llocal/tabbridge/viewer/DirectPair;',b'STATUS41',b'CONNECT41',b'Llocal/tabbridge/viewer/NativeCanvas;',b'Llocal/tabbridge/viewer/SavedMacs;',b'DIRECT40 ',b'PAIR39 ',b'NOWIFI39 ',b'/native/',b'/pointer/',b'Llocal/tabbridge/viewer/Viewer;',b'AndroidKeyStore',b'SHA256withECDSA',b'/input/',b'Llocal/tabbridge/viewer/Wireless;',b'Llocal/tabbridge/viewer/Touch;',b'Llocal/tabbridge/viewer/Scroll;',b'Landroid/media/AudioTrack;',b'/sound/',b'/mic/',b'Landroid/media/AudioRecord;',b'Llocal/tabbridge/viewer/UsbViewer;'])
    assert b'Connect with mic' not in code and b'Connect shares your microphone' in code
    assert b'local/tabbridge/bench' not in code
    if __import__('os').environ.get('VERIFY_DEX')=='1': assert code==dex()
assert n(code,32)==len(code)
assert n(code,8)==zlib.adler32(code[12:])
assert code[12:32]==hashlib.sha1(code[32:]).digest()
table=n(code,52)
mp=[struct.unpack_from('<HHII',code,table+4+i*12) for i in range(n(code,table))]
assert [e[3] for e in mp]==sorted(e[3] for e in mp)
for kind,zero,count,offset in mp:
    assert not zero and offset<len(code)
    if kind in (0,1,2,3,4,5,6,0x1000,0x1001,0x1002,0x1003,0x2001,0x2006):assert offset%4==0
print('Both renderers and the binary manifest verified. DEX offsets and checksums verified.')
session='a1b2c3d4-4444-3333-2222-123456789012'
for url in ('http://localhost:5555/#','https://127.0.0.1:3000/#','file:///abc/',
            'http://127.0.0.1.example:4444/#','http://127.0.0.1:44@otherhost/#'):
    assert not re.fullmatch(urlPattern,url+session)
assert re.fullmatch(urlPattern,'http://127.0.0.1:59876/#'+session)
print('Loopback URL checks passed.')
