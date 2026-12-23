"""Build a single viewer APK. Requires Java 17, Android API classes and D8."""
from pathlib import Path
import io, subprocess as sp, tempfile, struct, hashlib, zlib, zipfile, os

folder=Path(__file__).resolve().parent
def u(*a): return struct.pack('<'+'I'*len(a),*a)
def h(*a): return struct.pack('<'+'H'*len(a),*a)
def q(x): return struct.pack('<Q',x)
def lp(a): return u(len(a))+a
def leb(n): return bytes([n]) if n<128 else bytes([(n&127)|128])+leb(n>>7)
def align(n): return n+(-n%4)
def pad(a): return a.ljust(align(len(a)),b'\0')
def sha(a): return hashlib.sha256(a).digest()
def run(*args, payload=None):
    return sp.run(['openssl',*args],input=payload,capture_output=True,check=True).stdout

pkg='local.tabbridge.viewer'
urlPattern='http://127[.]0[.]0[.]1:[0-9]{1,5}/#[0-9A-Fa-f-]{36}'
def xml():
    ns='http://schemas.android.com/apk/res/android'
    attrs={'required':0x0101028e,'banner':0x010103f2,'icon':0x01010002,'permission':0x01010006,'label':0x01010001,'name':0x01010003,'exported':0x01010010,
           'screenOrientation':0x0101001e,'minSdkVersion':0x0101020c,
           'versionCode':0x0101021b,'versionName':0x0101021c,
           'noHistory':0x0101022d,'targetSdkVersion':0x01010270,
           'allowBackup':0x01010280,'hardwareAccelerated':0x010102d3,
           'usesCleartextTraffic':0x010104ec}
    words=sorted(attrs,key=attrs.get)
    def word(s):
        if s not in words: words.append(s)
        return words.index(s)
    nil=0xffffffff
    namespace=u(word('android'),word(ns))
    def node(kind,data):return h(kind,16)+u(16+len(data),1,nil)+data
    def item(key,v):
        k=word(key);idx=word(ns) if key in attrs else nil
        if key in ('icon','banner'): t,x,raw=1,v,nil
        elif type(v)==str: t,x,raw=3,word(v),word(v)
        elif type(v)==bool: t,x,raw=18,nil if v else 0,nil
        else:t,x,raw=16,v,nil
        return u(idx,k,raw,8+(t<<24),x)
    def tag(name,d,children=b''):
        base=u(nil,word(name))
        aa=b''.join(item(k,v) for k,v in sorted(d.items(),key=lambda p:attrs.get(p[0],0)))
        return node(0x102,base+h(20,20,len(d),0,0,0)+aa)+children+node(0x103,base)
    activity=tag('activity',dict(name=pkg+'.Viewer',exported=True,screenOrientation=6,noHistory=False),tag('intent-filter',{},tag('action',dict(name='android.intent.action.MAIN'))+tag('category',dict(name='android.intent.category.LAUNCHER'))+tag('category',dict(name='android.intent.category.LEANBACK_LAUNCHER'))))
    activity+=tag('activity',dict(name=pkg+'.UsbViewer',permission='android.permission.DUMP',exported=True,screenOrientation=6,noHistory=False))
    app=tag('application',dict(icon=0x7f010000,banner=0x7f010000,label='TabBridge Viewer',allowBackup=False,usesCleartextTraffic=True,hardwareAccelerated=True),activity)
    body=tag('manifest',dict(package=pkg,versionCode=19,versionName='1.0.0'),
       tag('uses-sdk',dict(minSdkVersion=26,targetSdkVersion=34))+
       tag('uses-permission',dict(name='android.permission.INTERNET'))+tag('uses-permission',dict(name='android.permission.ACCESS_NETWORK_STATE'))+tag('uses-permission',dict(name='android.permission.RECORD_AUDIO'))+
       b''.join(tag('uses-feature',dict(name=f,required=False)) for f in ('android.hardware.touchscreen','android.software.leanback','android.hardware.microphone'))+app)
    offsets=b'';pool=b''
    for s in words:
        offsets+=u(len(pool))
        pool+=h(len(s))+s.encode('utf-16le')+h(0)
    pool=pad(pool)
    off=28+len(offsets)
    st=h(1,28)+u(off+len(pool),len(words),0,0,off,0)+offsets+pool
    res=h(0x180,8)+u(8+len(attrs)*4,*sorted(attrs.values()))
    data=st+res+node(0x100,namespace)+body+node(0x101,namespace)
    return h(3,8)+u(len(data)+8)+data

def dex():
    sdk=Path(os.environ.get('ANDROID_HOME',Path.home()/'Library/Android/sdk'))
    tools=sorted(sdk.glob('build-tools/*/d8'))
    jars=sorted(sdk.glob('platforms/android-*/android.jar'))
    jar=Path(os.environ.get('ANDROID_JAR',jars[-1] if jars else sdk/'platforms/android-34/android.jar'))
    java=Path(os.environ.get('JAVA_HOME','/usr'))/'bin'
    r8=os.environ.get('R8_JAR')
    d8=[java/'java','-cp',r8,'com.android.tools.r8.D8'] if r8 else [os.environ.get('D8',tools[-1] if tools else 'd8')]
    if not jar.is_file():
        raise SystemExit('Set ANDROID_HOME or ANDROID_JAR for Android API 31 or newer.')
    with tempfile.TemporaryDirectory() as tmp:
        sp.run([java/'javac','-proc:none','--release','8','-cp',jar,'-d',tmp,*sorted(folder.glob('*.java'))],check=True)
        sp.run([*d8,'--min-api','26','--lib',jar,'--output',tmp,*sorted(Path(tmp).rglob('*.class'))],check=True)
        return (Path(tmp)/'classes.dex').read_bytes()

def resources():
    # A single drawable entry at 0x7f010000. Android 11 and later require
    # resources.arsc to be stored uncompressed on a 4-byte boundary.
    def pool(word):
        text=pad(h(len(word))+word.encode('utf-16le')+h(0))
        return h(1,28)+u(32+len(text),1,0,0,32,0,0)+text
    values=pool('res/drawable/launcher.png')
    types=pool('drawable')
    keys=pool('launcher')
    spec=h(0x202,16)+u(20,1,1,0)
    config=u(64)+bytes(10)+h(640)+bytes(48)
    entry=h(8,0)+u(0)+h(8,3<<8)+u(0)
    offset=20+len(config)+4
    table=h(0x201,20+len(config))+u(offset+len(entry),1,1,offset)+config+u(0)+entry
    children=types+keys+spec+table
    package=h(0x200,288)+u(288+len(children),0x7f)+pkg.encode('utf-16le').ljust(256,b'\0')+u(288,1,288+len(types),1,0)+children
    return h(2,12)+u(12+len(values)+len(package),1)+values+package

def pack(manifest,classes):
    b=io.BytesIO()
    with zipfile.ZipFile(b,'w',compression=zipfile.ZIP_DEFLATED) as archive:
        info=zipfile.ZipInfo('resources.arsc')
        archive.writestr(info,resources(),compress_type=zipfile.ZIP_STORED)
        archive.writestr('res/drawable/launcher.png',(folder/'launcher.png').read_bytes())
        archive.writestr('assets/Guide.txt',(folder/'Guide.txt').read_bytes())
        for pic in sorted(folder.glob('lesson*.png')):
            archive.writestr('assets/'+pic.name,pic.read_bytes())
        archive.writestr('AndroidManifest.xml',manifest)
        archive.writestr('classes.dex',classes)
    return b.getvalue()
def sign(blob):
    # Standard APK signature v2 with a locally generated application identity.
    end=blob[-22:];off=struct.unpack_from('<I',end,16)[0]
    assert end.startswith(b'PK\x05\x06') and blob[off:].startswith(b'PK\x01\x02')
    parts=(blob[:off],blob[off:-22],end)
    assert len(blob)<1048576
    digest=sha(b'\x5a'+u(len(parts))+b''.join(sha(b'\xa5'+lp(p)) for p in parts))
    with tempfile.TemporaryDirectory() as tmp:
        # Never distribute this directory. Updates must retain the certificate.
        identity=Path(os.environ.get('TABBRIDGE_SIGNING_DIR',folder.parent/'.signing'))
        identity.mkdir(mode=0o700,parents=True,exist_ok=True)
        key=identity/'key.pem'
        certfile=identity/'certificate.der'
        pub=tmp+'/pub.pem';sigfile=tmp+'/sig.bin'
        if not key.exists() and not certfile.exists():
            old=os.umask(0o077)
            try:
                certfile.write_bytes(run('req','-x509','-newkey','rsa:2048','-nodes','-keyout',key,
                  '-sha256','-days','10000','-subj','/CN=Local TabBridge Viewer','-outform','DER'))
            finally: os.umask(old)
        cert=certfile.read_bytes()
        if run('x509','-inform','DER','-pubkey','-noout',payload=cert)!=run('pkey','-in',key,'-pubout'):
            raise SystemExit("Viewer signing identity mismatch")
        public=run('pkey','-in',key,'-pubout','-outform','DER')
        Path(pub).write_bytes(run('pkey','-in',key,'-pubout'))
        alg=u(0x0103)
        signed=lp(lp(alg+lp(digest)))+lp(lp(cert))+lp(b'')
        sig=run('dgst','-sha256','-sign',key,payload=signed)
        Path(sigfile).write_bytes(sig)
        assert b'Verified OK' in run('dgst','-sha256','-verify',pub,'-signature',sigfile,payload=signed)
        signer=lp(signed)+lp(lp(alg+lp(sig)))+lp(public)
        v2=u(0x7109871a)+lp(lp(signer))
        pairs=q(len(v2))+v2
        size=q(24+len(pairs))
        block=size+pairs+size+b'APK Sig Block 42'
    return parts[0]+block+parts[1]+end[:16]+u(off+len(block))+end[20:]
if __name__=='__main__':
    out=folder/'TabBridgeViewer.apk'
    if out.exists() and os.environ.get('REBUILD')!='1':
        raise SystemExit('Existing signed APK retained. Use REBUILD=1 to compile again.')
    code=dex()
    apk=sign(pack(xml(),code))
    with zipfile.ZipFile(io.BytesIO(apk)) as archive:
        assert archive.testzip() is None and archive.read('classes.dex')==code
    out.write_bytes(apk)
    print(out,len(apk),'bytes',sha(apk).hex())
