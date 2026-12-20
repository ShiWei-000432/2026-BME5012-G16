from measure import *
import csv,collections
rows=[]
for line in (root/'data').read_text().splitlines():
 t,n,*a=line.split()
 rows.append((float(t),int(n),list(map(int,a))))
t0=next(t for t,n,a in rows if a[3])
with open('final/telemetry.csv','x') as fp:
 writer=csv.writer(fp,lineterminator='\n')
 writer.writerow('seconds,frame,bin,mode,step,templates,state,score,nextBin,x,y,width,ncc,color,edge,best,bestBin,n70,n75,n80,n85,n90,n95,n100,n105,n110,capture_deg,goal_deg,tracking,misses,round,confirm'.split(','))
 for t,n,a in rows:writer.writerow([round(t-t0,3),n]+a)
r=[(t,n,a) for t,n,a in rows if a[1]]
print(len(r),r[0][1],r[-1][1],round(r[-1][0]-r[0][0],2),round((len(r)-1)/(r[-1][0]-r[0][0]),2),collections.Counter(a[4] for t,n,a in r))
print('rescan',[(n,round(t-t0,1)) for t,n,a in r if a[4]==9 and a[2]==0])
print('corrections',[(n,a[24],a[25]) for t,n,a in r if a[4]==6 and a[24]!=a[25]][:30])
print('ranges',min(a[25] for t,n,a in r),max(a[25] for t,n,a in r))
