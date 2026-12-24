"""Desktop-only functional tests. Test keys exist only in memory."""
import ctypes as c, os, hashlib, datetime, tempfile, subprocess
from pathlib import Path
from cryptography import x509
from cryptography.hazmat.primitives import serialization as ser, hashes
from cryptography.hazmat.primitives.asymmetric import ec, utils
from cryptography.x509.oid import NameOID

if not __debug__: raise SystemExit("Run without Python optimisation.")
base=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(dir=base) as tmp:
    so=tmp+'/sim.so'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-shared','-fPIC','-DBV_HOST_TEST','-I../src',
                    'auth.c','chip.c','mock.c','transport.c','../src/u2f.c','-o',so],cwd=base,check=True)
    lib=c.CDLL(so)
curve=ec.SECP256R1()
att=ec.generate_private_key(curve)
name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,"Ephemeral BiteVault test")])
now=datetime.datetime.now(datetime.timezone.utc)
cert=(x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(att.public_key())
      .serial_number(1).not_valid_before(now-datetime.timedelta(minutes=1))
      .not_valid_after(now+datetime.timedelta(days=1)).sign(att,hashes.SHA256()).public_bytes(ser.Encoding.DER))
@c.CFUNCTYPE(c.c_int,c.c_int,c.c_void_p,c.c_uint,c.c_void_p)
def backend(op,src,n,dst):
    global key
    try:
        if op==0: out=hashlib.sha256(c.string_at(src,n)).digest()
        elif op in (1,2):
            sig=(att if op==1 else key).sign(c.string_at(src,n),ec.ECDSA(utils.Prehashed(hashes.SHA256())))
            out=b''.join(x.to_bytes(32,'big') for x in utils.decode_dss_signature(sig))
        elif op==3:
            key=ec.generate_private_key(curve)
            out=key.public_key().public_bytes(ser.Encoding.X962,ser.PublicFormat.UncompressedPoint)[1:]
        elif op==4: out=os.urandom(32)
        else: return -1
        c.memmove(dst,out,len(out))
        return 0
    except Exception: return -1
assert lib.setup_test(backend,cert,len(cert))
lib.bv_reset()
cid=bytes([255])*4
def exchange(tag,body):
    packet=cid+bytes([tag])+len(body).to_bytes(2,'big')+body[:57]
    lib.bv_receive(packet.ljust(64,b'\0'),0)
    for seq,i in enumerate(range(57,len(body),59)):
        lib.bv_receive((cid+bytes([seq])+body[i:i+59]).ljust(64,b'\0'),seq+1)
    buf=c.create_string_buffer(64)
    assert lib.bv_read(buf) and buf.raw[:5]==cid+bytes([tag])
    n=int.from_bytes(buf.raw[5:7],'big')
    msg=buf.raw[7:]
    seq=0
    while len(msg)<n:
        assert lib.bv_read(buf) and buf.raw[:5]==cid+bytes([seq])
        msg+=buf.raw[5:]
        seq+=1
    return msg[:n]
def apdu(op,body,mode=0,sw=0x9000):
    resp=exchange(0x83,bytes([0,op,mode,0,0])+len(body).to_bytes(2,'big')+body+b'\0\0')
    assert resp[-2:]==sw.to_bytes(2,'big'), (hex(sw),resp[-2:].hex())
    return resp[:-2]
nonce=os.urandom(8)
init=exchange(0x86,nonce)
assert init[:8]==nonce
cid=init[8:12]
assert apdu(3,b'')==b'U2F_V2'
app=hashlib.sha256(b'https://bitevault.test').digest()
challenge=os.urandom(32)
apdu(1,challenge+app,sw=0x6985)
lib.test_press()
reg=apdu(1,challenge+app)
assert reg[0]==5 and reg[1]==4
pub=reg[1:66]
kh=reg[67:67+reg[66]]
end=67+len(kh)
assert reg[end:end+len(cert)]==cert
x509.load_der_x509_certificate(cert).public_key().verify(reg[end+len(cert):],b'\0'+app+challenge+kh+pub,ec.ECDSA(hashes.SHA256()))
print('PASS  registration and attestation signature')
pk=ec.EllipticCurvePublicKey.from_encoded_point(curve,pub)
suffix=bytes([len(kh)])+kh
challenge=os.urandom(32)
apdu(2,challenge+app+suffix,7,0x6985)
apdu(2,challenge+os.urandom(32)+suffix,3,0x6a80)
apdu(2,challenge+app+suffix[:-1]+bytes([kh[-1]^1]),3,0x6a80)
apdu(2,challenge+app+suffix[:-1],3,0x6700)
for i in (1,2):
    challenge=os.urandom(32)
    apdu(2,challenge+app+suffix,3,0x6985)
    lib.test_press()
    auth=apdu(2,challenge+app+suffix,3)
    assert auth[:5]==bytes([1])+i.to_bytes(4,'big')
    pk.verify(auth[5:],app+auth[:5]+challenge,ec.ECDSA(hashes.SHA256()))
print('PASS  two verified sign-ins and increasing counter')
print('PASS  rejects missing press, wrong site, wrong handle and malformed request')
print('Desktop simulation only. No board was flashed or provisioned.')
