/* Does wininet write to the application's memory after the handle of a background read was closed?
 * (patches/wine/0013)
 *   x86_64-w64-mingw32-gcc -O1 -o latewrite.exe latewrite.c -lwininet
 *   python3 server.py port.txt &
 *   rekordbox --run cmd /c run.bat       run.bat: latewrite.exe PORT > out.txt
 * Without the patch 10 of 10 closed reads write afterwards, with it none. */
#include <windows.h>
#include <wininet.h>
#include <stdio.h>
static HANDLE done; static volatile HINTERNET opened; static volatile DWORD err;
static void CALLBACK cb(HINTERNET h,DWORD_PTR c,DWORD st,void *info,DWORD len){
    if(st==INTERNET_STATUS_HANDLE_CREATED) opened=*(HINTERNET*)info;
    if(st==INTERNET_STATUS_REQUEST_COMPLETE){ INTERNET_ASYNC_RESULT *r=info; err=r->dwResult?0:r->dwError; SetEvent(done); }
}
static HINTERNET open_url(HINTERNET net,const char *port,const char *path){
    char u[200]; sprintf(u,"http://127.0.0.1:%s%s",port,path); ResetEvent(done);
    HINTERNET h=InternetOpenUrlA(net,u,0,0,INTERNET_FLAG_NO_CACHE_WRITE|INTERNET_FLAG_RELOAD,1);
    if(!h){ if(GetLastError()!=ERROR_IO_PENDING||WaitForSingleObject(done,8000)) return 0; h=opened; }
    return h;
}
int main(int c,char**v){
    done=CreateEventA(0,0,0,0); int late=0,pend=0,n=10,good=0;
    HINTERNET net=InternetOpenA("t",INTERNET_OPEN_TYPE_DIRECT,0,0,INTERNET_FLAG_ASYNC); InternetSetStatusCallbackA(net,cb);
    BYTE *blk[10],*buf[10];
    for(int i=0;i<n;i++){
        HINTERNET h=open_url(net,v[1],"/slow"); if(!h){ printf("open failed %lu\n",GetLastError()); return 1; }
        INTERNET_BUFFERSW *b=calloc(1,sizeof *b); buf[i]=malloc(20000); b->dwStructSize=sizeof *b; b->lpvBuffer=buf[i]; b->dwBufferLength=20000;
        if(!InternetReadFileExW(h,b,IRF_ASYNC,1)&&GetLastError()==ERROR_IO_PENDING) pend++;
        InternetCloseHandle(h);
        memset(b,0xAA,sizeof *b); memset(buf[i],0xAA,20000); blk[i]=(BYTE*)b;      /* the program reuses its memory */
    }
    Sleep(2500);
    for(int i=0;i<n;i++){ int x=0,y=0; for(unsigned k=0;k<sizeof(INTERNET_BUFFERSW);k++) x+=blk[i][k]!=0xAA; for(int k=0;k<20000;k++) y+=buf[i][k]!=0xAA; if(x||y){ late++; if(late==1) printf("  first late write: %d bytes in the structure (length field now %#lx), %d in the buffer\n",x,((INTERNET_BUFFERSW*)blk[i])->dwBufferLength,y);} }
    printf("closed while reading: %d background reads, %d wrote to the program's memory afterwards\n",pend,late);
    for(int i=0;i<n;i++){                                             /* ordinary reads must still work */
        HINTERNET h=open_url(net,v[1],i%2?"/slow":"/fast"); BYTE *d=malloc(30000); DWORD pos=0; int ok=h!=0;
        while(ok){ INTERNET_BUFFERSW b={sizeof b}; b.lpvBuffer=d+pos; b.dwBufferLength=i%3?30000-pos:777; if(b.dwBufferLength>30000-pos) b.dwBufferLength=30000-pos; ResetEvent(done);
            if(!InternetReadFileExW(h,&b,IRF_ASYNC,1)){ if(GetLastError()!=ERROR_IO_PENDING||WaitForSingleObject(done,8000)||err){ ok=0; break; } }
            if(!b.dwBufferLength) break; pos+=b.dwBufferLength; if(pos>=30000) ok=0; }
        ok=ok&&pos==20000; for(DWORD k=0;ok&&k<pos;k++) if(d[k]!=k%251) ok=0;
        good+=ok; if(!ok) printf("  read %d wrong: %lu bytes, error %lu\n",i,pos,err); if(h) InternetCloseHandle(h);
    }
    printf("ordinary reads: %d of %d correct\n",good,n); return 0;
}
