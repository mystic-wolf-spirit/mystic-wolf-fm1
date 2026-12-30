# SPDX-License-Identifier: MPL-2.0
# python3 sound.py FILES: loudness, peak, brightness and the strongest low note of WAV files from the simulator
import sys, numpy as np, wave
for f in sys.argv[1:]:
    w=wave.open(f); n=w.getnframes(); sw=w.getsampwidth(); b=w.readframes(n); x=(np.frombuffer(b,'<i2')/32768. if sw==2 else (np.frombuffer(b,np.uint8).reshape(-1,3).astype(np.int32)@np.array([1,256,65536])<<8>>8)/8388608. if sw==3 else np.frombuffer(b,'<i4')/2147483648.).reshape(-1,w.getnchannels()); m=x.mean(1); X=np.abs(np.fft.rfft(m*np.hanning(len(m)))); F=np.fft.rfftfreq(len(m),1/w.getframerate()); P=X**2; k=np.argmax(X)
    print('%-12s %4.1fs rms %6.1f dB peak %.2f dc %+.3f centre %5d Hz strongest %6.1f Hz  side/mid %.2f  biggest step %.2f'%(f.split('/')[-1],len(m)/w.getframerate(),20*np.log10(np.sqrt((x**2).mean())+1e-9),np.abs(x).max(),m.mean(),(P*F).sum()/P.sum(),F[k],np.std(x[:,0]-x[:,1])/(np.std(x[:,0]+x[:,1])+1e-9),np.abs(np.diff(m)).max()))
