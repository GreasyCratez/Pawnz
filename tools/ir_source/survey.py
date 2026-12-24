"""Prints what each source impulse is: rate, channels, length to -30/-60 dB, tone bands."""
import sys,glob,os,struct,numpy as np
def read(f):
    b=open(f,'rb').read();i=12;fmt=None
    while i<len(b)-8:
        k,n=b[i:i+4],struct.unpack('<I',b[i+4:i+8])[0]
        if k==b'fmt ': fmt=struct.unpack('<HHIIHH',b[i+8:i+24]); sub=b[i+32:i+34] if n>=26 else b''
        if k==b'data': d=b[i+8:i+8+n]; break
        i+=8+n+(n&1)
    t,c,r,_,_,bits=fmt
    if t==0xFFFE: t=struct.unpack('<H',sub)[0]
    if t==3: x=np.frombuffer(d[:len(d)//(bits//8)*(bits//8)],'<f%d'%(bits//8)).astype(float)
    elif bits==16: x=np.frombuffer(d[:len(d)//2*2],'<i2')/32768.
    elif bits==32: x=np.frombuffer(d[:len(d)//4*4],'<i4')/2**31
    else:
        a=np.frombuffer(d[:len(d)//3*3],np.uint8).reshape(-1,3).astype(np.int32); v=a[:,0]|a[:,1]<<8|a[:,2]<<16; x=(v-((v>>23)<<24))/2**23
    return r,x[:len(x)//c*c].reshape(-1,c)
if __name__=='__main__':
    for f in sorted(glob.glob(sys.argv[1]+'/*.wav')):
        r,x=read(f); m=x.mean(1); p=np.argmax(abs(m)); e=np.cumsum(m[::-1]**2)[::-1]; e/=e[0]
        t=[np.argmax(e<10**(-d/10))/r*1000 for d in (20,40,60)]
        S=abs(np.fft.rfft(m,1<<17))**2; q=np.fft.rfftfreq(1<<17,1/r); B=[]
        for c in (63,125,250,500,1000,2000,4000,8000,16000):
            s=(q>c/1.41)&(q<c*1.41); B.append(10*np.log10(S[s].mean()+1e-20))
        B=np.array(B)-max(B)
        print('%-46s %d ch%d %6.0fms pk@%5.1f  20/40/60: %5.0f %5.0f %5.0f | '%(os.path.basename(f)[:46],r,x.shape[1],len(x)/r*1000,p/r*1000,*t)+' '.join('%4.0f'%b for b in B))
