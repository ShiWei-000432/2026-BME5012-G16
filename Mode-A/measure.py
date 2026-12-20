import sys,cv2,numpy as np,pathlib
root=pathlib.Path(sys.argv[1])
def metrics(a):
 p=a.astype('int16')
 colorful=(np.abs(p[1::2,:,0]-p[1::2,:,2])+np.abs(p[1::2,:,1]-p[1::2,:,0]))>100
 jumps=np.abs(p[1::2]-p[::2]).sum(2)>70
 return int(((colorful&jumps).sum(0)>=7).sum())
if __name__=='__main__':
 for path in [pathlib.Path('samples'),root]:
  frames=sorted(path.glob('[0-9]*.png'))
  if path==root:frames=frames[:40]
  a=[metrics(cv2.imread(str(f))[::6,::6]) for f in frames]
  print(path.name,len(a),sum(x>=5 for x in a),min(a),max(a))
