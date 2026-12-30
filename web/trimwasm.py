# SPDX-License-Identifier: MPL-2.0
# An older linker writes memory that starts as nothing into the file. This leaves the long runs of nothing out: memory is nothing anyway.
import sys
b=open(sys.argv[1],'rb').read()
def ru(b,i):
    r=s=0
    while 1:
        c=b[i]; i+=1; r|=(c&127)<<s; s+=7
        if c<128: return r,i
def rs(b,i):
    r=s=0
    while 1:
        c=b[i]; i+=1; r|=(c&127)<<s; s+=7
        if c<128: return (r-(1<<s) if c&64 else r),i
def wu(v):
    o=bytearray()
    while 1:
        c=v&127; v>>=7
        o.append(c|(128 if v else 0))
        if not v: return bytes(o)
def ws(v):
    o=bytearray()
    while 1:
        c=v&127; v>>=7; done=(v==0 and not c&64) or (v==-1 and c&64)
        o.append(c|(0 if done else 128))
        if done: return bytes(o)
out=bytearray(b[:8]); i=8
while i<len(b):
    t=b[i]; n,j=ru(b,i+1); body=b[j:j+n]; i=j+n
    if t==0: continue                                  # names and notes: not needed to run
    if t==12: continue
    if t==11:
        c,k=ru(body,0); segs=[]
        for _ in range(c):
            f,k=ru(body,k); assert f==0 and body[k]==0x41; at,k=rs(body,k+1); assert body[k]==0x0b; m,k=ru(body,k+1); d=body[k:k+m]; k+=m
            p=0
            while p<m:
                while p<m and d[p]==0: p+=1
                if p>=m: break
                q=p
                while 1:
                    z=d.find(b'\0'*24,q)
                    if z<0: q=m; break
                    q=z; break
                segs.append((at+p,d[p:q].rstrip(b'\0') or b'\0')); p=q
        body=wu(len(segs))+b''.join(b'\0\x41'+ws(a)+b'\x0b'+wu(len(d))+d for a,d in segs)
    out+=bytes([t])+wu(len(body))+body
open(sys.argv[2],'wb').write(out); print(len(b),'->',len(out))
