/* Which OpenGL drawing styles leak graphics memory? "l" (glMultiDrawArrays from client memory) does in Mesa 26.3.0-devel and
 * 26.3.1; see patches/wine/0014. Native Linux program, no Wine needed.
 *   gcc -O1 -o leak leak.c -lEGL -lGL && ./leak l 4800 && ./leak c 4800 */
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static double maps(void){ FILE*f=fopen("/proc/self/maps","r"); char l[512]; double t=0; while(fgets(l,512,f)) if(strstr(l,"renderD")){ unsigned long a,b; sscanf(l,"%lx-%lx",&a,&b); t+=b-a; } fclose(f); return t/1048576; }
int main(int c,char**v){
    const char *m=c>1?v[1]:"c"; int frames=c>2?atoi(v[2]):600;
    EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,0,0); eglInitialize(d,0,0); eglBindAPI(EGL_OPENGL_API);
    EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_BIT,EGL_RED_SIZE,8,EGL_NONE},n; EGLConfig cf; eglChooseConfig(d,ca,&cf,1,&n);
    EGLint pa[]={EGL_WIDTH,1600,EGL_HEIGHT,421,EGL_NONE}; EGLSurface s=eglCreatePbufferSurface(d,cf,pa); EGLContext x=eglCreateContext(d,cf,0,0); eglMakeCurrent(d,s,s,x);
    static float p[8192][2], col[8192][4]; static unsigned short id[12288]; for(int i=0;i<8192;i++){p[i][0]=i%100*.01f;p[i][1]=i%77*.01f;} for(int i=0;i<12288;i++) id[i]=i%8192;
    double m0=0; GLint first[64]; GLsizei cnt[64]; for(int i=0;i<64;i++){first[i]=i*4;cnt[i]=4;}
    for(int f=0;f<frames;f++){
        if(f==frames/4) m0=maps();
        if(strchr(m,'m')){ eglMakeCurrent(d,0,0,0); eglMakeCurrent(d,s,s,x); }
        glClear(GL_COLOR_BUFFER_BIT);
        if(strchr(m,'c')) for(int i=0;i<40;i++){ glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glVertexPointer(2,GL_FLOAT,0,p); glColorPointer(4,GL_FLOAT,0,col); glDrawElements(GL_TRIANGLES,600,GL_UNSIGNED_SHORT,id); glDrawArrays(GL_QUADS,0,400); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY); }
        if(strchr(m,'l')) for(int i=0;i<10;i++){ glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2,GL_FLOAT,0,p); glMultiDrawArrays(GL_LINE_STRIP,first,cnt,64); glDisableClientState(GL_VERTEX_ARRAY); }
        if(strchr(m,'b')) for(int i=0;i<200;i++){ glBegin(GL_LINES); glVertex2f(0,0); glVertex3f(1,1,0); glEnd(); }
        if(strchr(m,'v')){ GLuint b; glGenBuffers(1,&b); glBindBuffer(GL_ARRAY_BUFFER,b); glBufferData(GL_ARRAY_BUFFER,16,p,GL_STATIC_DRAW); glVertexAttribPointer(0,2,GL_SHORT,0,4,0); glEnableVertexAttribArray(0); glDrawArrays(GL_TRIANGLE_STRIP,0,4); glBindBuffer(GL_ARRAY_BUFFER,0); glDisableVertexAttribArray(0); glDeleteBuffers(1,&b); }
        if(strchr(m,'s')){ GLuint b[2]; glGenBuffers(2,b); glBindBuffer(GL_ARRAY_BUFFER,b[0]); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,b[1]); glBufferData(GL_ELEMENT_ARRAY_BUFFER,3072,id,GL_STREAM_DRAW); glBufferData(GL_ARRAY_BUFFER,8192,0,GL_STREAM_DRAW);
            glVertexAttribPointer(0,2,GL_FLOAT,0,8,0); glEnableVertexAttribArray(0); for(int i=0;i<4;i++){ glBufferSubData(GL_ARRAY_BUFFER,0,8192,p); glDrawElements(GL_TRIANGLES,900,GL_UNSIGNED_SHORT,0);} glDisableVertexAttribArray(0); glBindBuffer(GL_ARRAY_BUFFER,0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0); glDeleteBuffers(2,b); }
        if(strchr(m,'t')){ GLuint t; static char px[1024*64*4]; glGenTextures(1,&t); glBindTexture(GL_TEXTURE_2D,t); glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1024,64,0,GL_BGRA,GL_UNSIGNED_BYTE,px); glEnable(GL_TEXTURE_2D); glBegin(GL_QUADS); glVertex2f(0,0);glVertex2f(1,0);glVertex2f(1,1);glVertex2f(0,1); glEnd(); glDisable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,0); glDeleteTextures(1,&t); }
        glFlush(); if(f%4==0) glFinish();
    }
    glFinish(); double m1=maps(); printf("%-8s %-28.28s %5.0f -> %5.0f MB  %+.0f MB in %d frames  err %x\n",m,(char*)glGetString(GL_RENDERER),m0,m1,m1-m0,frames-frames/4,glGetError()); return 0;
}
