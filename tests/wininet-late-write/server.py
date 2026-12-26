import socket,threading,time,sys
s=socket.socket(); s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1); s.bind(('127.0.0.1',0)); s.listen(50); open(sys.argv[1],'w').write(str(s.getsockname()[1]))
body=bytes(i%251 for i in range(20000))
def one(c):
    try:
        r=c.recv(4096).decode('latin1'); d=1.0 if '/slow' in r else 0
        c.sendall(b'HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: 20000\r\nConnection: close\r\n\r\n'+body[:100])
        time.sleep(d); c.sendall(body[100:]); time.sleep(.2); c.close()
    except OSError: pass
while 1: threading.Thread(target=one,args=(s.accept()[0],),daemon=True).start()
