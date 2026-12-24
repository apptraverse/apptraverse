import socket, struct, signal, sys, collections
counts=collections.Counter()
def stop(*_):
    for key, count in counts.items():
        print(*key, count)
    sys.exit(0)
signal.signal(signal.SIGTERM,stop)
dev=sys.argv[1]
s=socket.socket(socket.AF_PACKET,socket.SOCK_RAW,socket.htons(3))
s.bind((dev,3))
while True:
    data,info=s.recvfrom(65536)
    if info[2]==socket.PACKET_OUTGOING or len(data)<42 or data[12:14]!=b'\x08\x00' or data[23]!=17:
        continue
    offset=14+(data[14]&15)*4
    src=socket.inet_ntoa(data[26:30])
    dst=socket.inet_ntoa(data[30:34])
    if src not in ('10.77.240.1','10.77.240.2','10.77.240.3'): continue
    sport,dport,length=struct.unpack_from('!HHH',data,offset)
    payload=data[offset+8:offset+length]
    tag=14695981039346656037
    for byte in payload: tag=((tag^byte)*1099511628211)&0xffffffffffffffff
    counts[(src+':'+str(sport),dst+':'+str(dport),len(payload),f'{tag:016x}')]+=1
