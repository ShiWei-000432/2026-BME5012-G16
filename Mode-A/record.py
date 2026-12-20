import time,json,urllib.request as u,pathlib
root=pathlib.Path(__file__).parent/'video'
def read(k):return u.urlopen('http://127.0.0.1:8765/'+k,timeout=1).read()
end=time.time()+1200
while time.time()<end and not (root/'stop').exists():
 try:
  a=json.loads(read('api/state'));p=root/str(a['frames'])
  if a['status']=='在线' and not p.with_suffix('.png').exists():
   b=read('frame.png')
   if json.loads(read('api/state'))['frames']==a['frames']:
    p.with_suffix('.png').write_bytes(b)
    with open(root/'data','a') as f:print(time.monotonic(),p.name,*a['active'],file=f)
 except Exception:pass
 time.sleep(.08)
