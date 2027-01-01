"""Compare exact per-cell P5/P6 evidence; do not confuse freed reservations
with net traversable acreage. All sets are fixed 36x36 atlas cell IDs."""
import csv,argparse,json,statistics
from pathlib import Path

def read(path):
    with Path(path).open(newline='') as f:
        return {(int(r['sample']),int(r['floor'])):r for r in csv.DictReader(f)}

def bits(s):
    if len(s)!=324:raise ValueError('36x36 expected')
    return {4*i+j for i,c in enumerate(s) for j in range(4) if int(c,16)>>j&1}

def summarize(a,b):
    if a.keys()!=b.keys():raise ValueError('unmatched samples')
    rows=[]
    for k in sorted(a):
        p,q=a[k],b[k]
        oldres,newres=bits(p['reservedMask']),bits(q['reservedMask'])
        oldopen,newopen=bits(p['rawMask']),bits(q['rawMask'])
        oldreach,newreach=bits(p['reachMask']),bits(q['reachMask'])
        released=oldres-newres
        rows.append(dict(sample=k[0],floor=k[1],request=int(p['request_floor']),p5_seed=int(p['actual_floor']),p6_seed=int(q['actual_floor']),
            p5_reserve=len(oldres),p6_reserve=len(newres),released=len(released),
            released_new_raw=len(released&(newopen-oldopen)),
            released_now_explorable=len(released&newreach),
            released_new_explorable=len(released&(newreach-oldreach)),
            p5_explorable=len(oldreach),p6_explorable=len(newreach),net_explorable=len(newreach)-len(oldreach),
            newly_explorable_total=len(newreach-oldreach),retired_explorable_total=len(oldreach-newreach),
            door_ok=int(q['doorOk']),route_ok=int(q['route']),
            overlaps=sum(int(q[key]) for key in ('roomBan','lootBan','objectBan','circuitBan','actorBan','wetBan','residueBan'))))
    return rows

def main():
    parser=argparse.ArgumentParser();parser.add_argument('old');parser.add_argument('new');parser.add_argument('out',type=Path)
    args=parser.parse_args();rows=summarize(read(args.old),read(args.new))
    with args.out.open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]));writer.writeheader();writer.writerows(rows)
    means=[];fields=list(rows[0])[5:16]
    for floor in range(1,9):
        subset=[r for r in rows if r['floor']==floor]
        means.append(dict(floor=floor,n=len(subset),**{key:round(statistics.mean(r[key] for r in subset),2) for key in fields},doors=sum(r['door_ok'] for r in subset),routes=sum(r['route_ok'] for r in subset),overlaps=sum(r['overlaps'] for r in subset)))
    print(json.dumps(dict(maps=len(rows),same_adopted=sum(r['p5_seed']==r['p6_seed'] for r in rows),
        p6_doors_ok=sum(r['door_ok'] for r in rows),p6_routes_ok=sum(r['route_ok'] for r in rows),overlaps=sum(r['overlaps'] for r in rows),means=means),indent=2))
if __name__=='__main__':main()
