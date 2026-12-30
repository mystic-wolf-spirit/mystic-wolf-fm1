# SPDX-License-Identifier: MPL-2.0
# python3 fuzz.py SEED PRESSES > script: random hands on the panel, for the simulator
import random,sys
r=random.Random(int(sys.argv[1])); n=int(sys.argv[2]); B="FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split(); E="SELECT ALGO PRESET K1 K2 K3 K4".split(); print("wait 1000")
for i in range(n):
    k=r.random()
    if k<.3: print("tap",r.choice(B))
    elif k<.6: print("tapkey w%d"%r.randrange(16))
    elif k<.7: b=r.randrange(11); print("key b%d down\nwait %d\nkey b%d up"%(b,r.choice([20,300,2500]),b))
    elif k<.84: print("turn",r.choice(E),r.choice([-30,-3,-1,1,1,3,30]))
    elif k<.9: print("press EDIT\nturn %s %d\nwait %d\nrelease EDIT"%(r.choice(E),r.choice([-30,-2,2,30]),r.choice([20,500])))
    elif k<.95: b=r.choice(["SAVE","HOME"]); print("press %s\nwait %d\ntapkey w%d\nrelease %s"%(b,r.choice([20,600]),r.randrange(16),b))
    elif k<.952: pass
    elif k<.97: b=r.choice(["ARP","GLO","SEQ","ENV","LFO","REC"]); print("press %s\nwait 450\nrelease %s"%(b,b)); [print("turn K%d %d\nwait 40\nkey w%d down\nwait %d\nkey w%d up"%(r.randrange(1,5),r.choice([-3,-1,1,2,9]),w,r.choice([5,400]),w)) for w in r.sample(range(16),5)]
    elif k<.975: print("reboot\nwait 900")
    else:
        a=r.sample(range(16),6); print("\n".join("key w%d down"%x for x in a)); print("wait 500"); print("\n".join("key w%d up"%x for x in a))
    print("wait",r.choice([5,30,120,400,1500]))
    if i%25==24: print("expect ok 1")
print("expect ok 1\nexpect peak_db_max 0")
