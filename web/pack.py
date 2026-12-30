# SPDX-License-Identifier: MPL-2.0
# python3 pack.py: puts the page in one file, Try Mystic Wolf.html in the fm1 folder
import base64, json
b=lambda f: base64.b64encode(open(f,'rb').read()).decode()
data='const WASM = "%s";\nconst WORKLET = %s;\n'%(b('mystic-wolf.wasm'),json.dumps(open('machine.js').read()+open('worklet.js').read()))
h=open('page.html').read().replace('@FONT@',b('barlow800.woff2'))
for f,t in (('data.js',data+open('machine.js').read()),('page.js',open('page.js').read())):
    s='<script src="%s"></script>'%f; assert s in h and '</script' not in t; h=h.replace(s,'<script>\n'+t+'</script>')
open('../../../Try Mystic Wolf.html','w').write(h); print(len(h)//1024,'KB')
