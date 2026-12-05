// SMART ELEVATOR CONTROL SYSTEM - main.cpp
// C++11 / OpenGL / GLUT. Windows sound uses WinMM (link -lwinmm).
// G: full map, U: campus, T: nearby town, F: follow shuttle 1.
// Continuous rounded loop, two stops, student return journeys, 3 independent lifts.
// Fictional campus and town test environment; all geometry and audio generated in code.
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#endif
#include <GL/glut.h>
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <cstdint>
#include <cstring>

#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif

using namespace std;

// --- TOWN & BUILDING CONSTANTS ---
const int NUM_BUILDINGS = 3;
const int NUM_FLOORS = 7;
const int MAX_CAPACITY = 6;
const int CABIN_SLOTS = 7; // sixth is legal; seventh triggers overload

// --- INTERACTIVE 7-STORY BUILDING STRUCTURE ---
struct SmartBuilding {
    string name;
    float x, z;
    float r, g, b;
    float currentY;
    float targetY;
    int currentFloor;
    int targetFloor;
    float doorOpenAmount;
    bool doorsOpening;
    bool isMoving;
    int doorWaitTimer;
    bool isOverloaded;
    bool emergencyActive;
    bool callButtonLit[NUM_FLOORS];
    int manualOverrideTimer;
    bool manualDoorMode;
    bool holdDoorsOpen;
};

vector<SmartBuilding> buildings;
int overloadTicks[NUM_BUILDINGS]={0};
bool boardingLocked[NUM_BUILDINGS]={false};
int overloadEvents=0;
float detailFov=45.f;
int selectedBuilding = -1;

// --- TOWN RESIDENTS & PASSENGERS ---
struct Person {
    float x, y, z;
    float targetX, targetZ;
    int buildingIdx;
    int startFloor;
    int destFloor;
    int state;
    float r, g, b;
    float walkPhase;
    float armRaise;
    int classTimer; // classroom dwell time
    int busId;
    bool toCampus;
};

vector<Person> people;

// --- TOWN CARS ---
struct Car {
    float x, z;
    float speedX;
    float r, g, b;
};

vector<Car> cars;

// --- SMOOTH CAMERA ---
float camTargetX = 18.0f, camTargetY = 1.5f, camTargetZ = 11.0f;
float desiredTargetX = 18.0f, desiredTargetY = 1.5f, desiredTargetZ = 11.0f;
float camDistance = 112.0f;
float desiredDistance = 112.0f;
float camAngleX = 0.0f;
float camAngleY = 49.0f;
float desiredAngleY = 49.0f;

int winWidth = 1200, winHeight = 700;
int lastMouseX = 0, lastMouseY = 0;
int clickStartX = 0, clickStartY = 0;
bool isDragging = false;
bool followCabinCam = false;
int alarmTick = 0;
// Graphics only: no changes to lift capacity, bus routes or passenger AI.
// 0=Low, 1=Balanced (default), 2=High.
int graphicsQuality=1;
unsigned int sceneryCache=0;
int cachedQuality=-1;
int renderedFrames=0, fpsClock=0;
float measuredFPS=0;
float viewX=18, viewY=1.5f, viewZ=11;
const char* qualityName(){return graphicsQuality==0?"LOW":graphicsQuality==1?"BALANCED":"HIGH";}



// --- REAL-TIME PROCEDURAL SOUND (Windows WinMM, no WAV files needed) ---
bool soundEnabled = true, soundReady = false, showInteriors = true;
int inspectFloor = 0; // 0 = normal camera, otherwise selected classroom floor
// A single continuous, rounded, one-way route through both districts.
struct RoutePoint { float x,z,d; };
vector<RoutePoint> route;
float routeLength=0, stopDistance[2]={0,0}; // 0 campus, 1 town
const float STOP_X[2]={5.f,44.f}, STOP_Z[2]={1.65f,24.0f};
const int BUS_CAPACITY=10;
struct Bus { float x,z,speed,distance,heading; int wait,stop; };
int delivered=0, returned=0;
int cameraMode=0; // 0 orbit, 1 follow bus
void routePoint(float x,float z){
 float d=0;if(!route.empty()){float dx=x-route.back().x,dz=z-route.back().z;d=route.back().d+sqrtf(dx*dx+dz*dz);}
 route.push_back({x,z,d});
}
void routeArc(float x,float z,float a){for(int i=1;i<=16;i++){float t=(a+i*90.f/16.f)*.01745329252f;routePoint(x+3*cosf(t),z+3*sinf(t));}}
void initRoute(){route.clear();routePoint(-25,-.6f);routePoint(5,-.6f);stopDistance[0]=route.back().d;routePoint(62,-.6f);routeArc(62,2.4f,-90);routePoint(65,23);routeArc(62,23,0);routePoint(44,26);stopDistance[1]=route.back().d;routePoint(-25,26);routeArc(-25,23,90);routePoint(-28,2.4f);routeArc(-25,2.4f,180);routeLength=route.back().d;}
void locateBus(Bus& b){
 float d=b.distance;size_t i=1;while(i+1<route.size() && route[i].d<d)i++;
 const RoutePoint& a=route[i-1];const RoutePoint& c=route[i];float u=(d-a.d)/(c.d-a.d);
 b.x=a.x+(c.x-a.x)*u;b.z=a.z+(c.z-a.z)*u;b.heading=-atan2f(c.z-a.z,c.x-a.x)*57.29578f;
}
float forwardGap(float from,float to){float d=to-from;return d<0?d+routeLength:d;}
int busLoad(int id){int n=0;for(const Person& p:people)if(p.busId==id && (p.state==9 || p.state==10 || p.state==11))n++;return n;}
void queueTarget(Person& p,size_t i){int stop=p.toCampus?1:0;p.targetX=STOP_X[stop]+((int)(i%5)-2)*.43f;p.targetZ=STOP_Z[stop]+(stop==1?-1:1)*.38f*(int)(i/5%4);}

vector<Bus> buses;
vector<Car> highwayCars;
enum SoundEvent { CLICK, DING, DOOR_OPEN, DOOR_CLOSE, BUS_HORN };
#ifdef _WIN32
const int AUDIO_RATE=22050, AUDIO_N=1024, AUDIO_BUFFERS=4;
const float PI_AUDIO=3.14159265359f;
struct Voice { SoundEvent kind; int age; int length; };
vector<Voice> voices;
HWAVEOUT waveDevice=NULL;
WAVEHDR waveHeaders[AUDIO_BUFFERS]={};
short waveSamples[AUDIO_BUFFERS][AUDIO_N]={};
bool wavePrepared[AUDIO_BUFFERS]={};
unsigned int noiseSeed=918273u;
unsigned long long sampleClock=0;
float waveNoise(){noiseSeed=noiseSeed*1664525u+1013904223u;return ((noiseSeed>>16)/32767.5f)-1.f;}
float tone(float phase){return sinf(phase*2*PI_AUDIO);}
void playEffect(SoundEvent k){
 if(!soundReady || !soundEnabled)return;
 const float duration[]={.10f,.80f,.45f,.45f,.42f};
 if(voices.size()<24)voices.push_back({k,0,(int)(duration[k]*AUDIO_RATE)});
}
void fillAudio(short* out){
 bool moving=false,alarm=false;
 for(size_t j=0;j<buildings.size();j++){moving=moving||buildings[j].isMoving;alarm=alarm||buildings[j].emergencyActive||buildings[j].isOverloaded;}
 for(int i=0;i<AUDIO_N;i++,sampleClock++){
  float t=(float)(sampleClock%(AUDIO_RATE*120ull))/AUDIO_RATE;
  float n=waveNoise(), v=0;
  if(soundEnabled){
   // Distant road rumble and occasional bird calls.
   v=.015f*tone(t*47)+.009f*tone(t*81)+.007f*n;
   float bird=fmodf(t,5.7f);if(bird<.48f){float e=sinf(PI_AUDIO*bird/.48f);v+=.024f*e*tone(1700*bird+1600*bird*bird)*(.5f+.5f*tone(bird*12));}
   if(moving)v+=.038f*tone(t*108)+.017f*tone(t*216);
   if(alarm && fmodf(t,.8f)<.46f)v+=.19f*tone(t*(fmodf(t,.8f)<.23f?880:660));
  }
  for(size_t j=0;j<voices.size();){Voice& a=voices[j];float u=(float)a.age/AUDIO_RATE, e=1.f-(float)a.age/a.length, k=0;
   if(a.kind==CLICK)k=.20f*tone(1050*u)*e;
   else if(a.kind==DING)k=.23f*expf(-4*u)*(tone(784*u)+.45f*tone(1176*u));
   else if(a.kind==DOOR_OPEN || a.kind==DOOR_CLOSE)k=.10f*sinf(PI_AUDIO*(1-e))*(.6f*tone(130*u+80*u*u)+.4f*n);
   else if(a.kind==BUS_HORN)k=.12f*e*(tone(310*u)+.55f*tone(410*u));
   if(soundEnabled)v+=k;
   if(++a.age>=a.length){voices[j]=voices.back();voices.pop_back();}else ++j;
  }
  v=std::max(-1.f,std::min(1.f,v));out[i]=(short)(v*29000);
 }
}
void stopAudio(){if(!waveDevice)return;waveOutReset(waveDevice);for(int i=0;i<AUDIO_BUFFERS;i++)if(wavePrepared[i])waveOutUnprepareHeader(waveDevice,&waveHeaders[i],sizeof(WAVEHDR));waveOutClose(waveDevice);waveDevice=NULL;soundReady=false;}
void initAudio(){WAVEFORMATEX fmt={};fmt.wFormatTag=WAVE_FORMAT_PCM;fmt.nChannels=1;fmt.nSamplesPerSec=AUDIO_RATE;fmt.wBitsPerSample=16;fmt.nBlockAlign=2;fmt.nAvgBytesPerSec=AUDIO_RATE*2;
 if(waveOutOpen(&waveDevice,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){waveDevice=NULL;return;}
 for(int i=0;i<AUDIO_BUFFERS;i++){waveHeaders[i].lpData=(LPSTR)waveSamples[i];waveHeaders[i].dwBufferLength=sizeof(waveSamples[i]);if(waveOutPrepareHeader(waveDevice,&waveHeaders[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR){stopAudio();return;}wavePrepared[i]=true;fillAudio(waveSamples[i]);if(waveOutWrite(waveDevice,&waveHeaders[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR){stopAudio();return;}}
 soundReady=true;atexit(stopAudio);
}
void pumpAudio(){if(!soundReady)return;for(int i=0;i<AUDIO_BUFFERS;i++)if(waveHeaders[i].dwFlags&WHDR_DONE){fillAudio(waveSamples[i]);if(waveOutWrite(waveDevice,&waveHeaders[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR){stopAudio();return;}}}
#else
void playEffect(SoundEvent){} void initAudio(){} void pumpAudio(){}
#endif

// --- 2D & 3D TEXT HELPERS ---
void drawText2D(float x, float y, const string& text, void* font = GLUT_BITMAP_HELVETICA_12) {
    glRasterPos2f(x, y);
    for (size_t i = 0; i < text.length(); i++) {
        glutBitmapCharacter(font, text[i]);
    }
}

void drawText3D(float x, float y, float z, const string& text) {
    glRasterPos3f(x, y, z);
    for (size_t i = 0; i < text.length(); i++) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, text[i]);
    }
}

// --- COMMAND HELPERS ---
void commandFloor(int floorNum) {
    if (selectedBuilding < 0 || selectedBuilding >= NUM_BUILDINGS) selectedBuilding = 0;
    SmartBuilding& b = buildings[selectedBuilding];
    if (b.emergencyActive || b.isOverloaded) return;

    playEffect(CLICK);
    b.targetFloor = floorNum;
    b.targetY = (float)(floorNum - 1);
    b.doorsOpening = false;
    b.holdDoorsOpen = false;
    b.doorWaitTimer = 0;
    b.manualOverrideTimer = 600; // 10 seconds of full user priority
    if(!b.isMoving && fabs(b.currentY-b.targetY)<.02f && !b.manualDoorMode){b.doorsOpening=true;b.doorWaitTimer=90;}
}

void commandOpenDoors() {
    if (selectedBuilding < 0 || selectedBuilding >= NUM_BUILDINGS) selectedBuilding = 0;
    SmartBuilding& b = buildings[selectedBuilding];
    if (!b.isMoving && fabs(b.currentY-roundf(b.currentY))<.02f) {
        b.doorsOpening = true;
        b.holdDoorsOpen = true;
        b.manualOverrideTimer = 600;
    }
}

void commandCloseDoors() {
    if (selectedBuilding < 0 || selectedBuilding >= NUM_BUILDINGS) selectedBuilding = 0;
    SmartBuilding& b = buildings[selectedBuilding];
    if (!b.emergencyActive && !b.isOverloaded) {
        b.doorsOpening = false;
        b.holdDoorsOpen = false;
        b.doorWaitTimer = 0;
        b.manualOverrideTimer = 300;
    }
}

void flyToBuilding(int idx) {
    selectedBuilding = idx;
    cameraMode=0; camAngleX=0; detailFov=45.f;
    inspectFloor = 0;
    followCabinCam = false;
    if (idx >= 0 && idx < (int)buildings.size()) {
        desiredTargetX = buildings[idx].x;
        desiredTargetY = 2.8f;
        desiredTargetZ = buildings[idx].z;
        desiredDistance = 13.5f;
        desiredAngleY = 19.0f;
    } else {
        desiredTargetX = 18.0f;
        desiredTargetY = 1.5f;
        desiredTargetZ = 11.0f;
        desiredDistance = 112.0f;
        desiredAngleY = 49.0f;
    }
}

// --- INITIALIZE TOWN ---
void initTown() {
    buildings.clear();
    overloadEvents=0;for(int i=0;i<NUM_BUILDINGS;i++){overloadTicks[i]=0;boardingLocked[i]=false;}
    SmartBuilding b1 = { "ENGINEERING BLOCK", -11.0f, -6.5f, 0.20f, 0.58f, 0.90f, 0.0f, 0.0f, 1, 1, 0.0f, false, false, 0, false, false, {false}, 0, false, false };
    SmartBuilding b2 = { "ACADEMIC BLOCK",   0.0f, -7.5f, 0.15f, 0.78f, 0.68f, 0.0f, 0.0f, 1, 1, 0.0f, false, false, 0, false, false, {false}, 0, false, false };
    SmartBuilding b3 = { "CENTRAL LIBRARY",    11.0f, -6.5f, 0.88f, 0.45f, 0.22f, 0.0f, 0.0f, 1, 1, 0.0f, false, false, 0, false, false, {false}, 0, false, false };
    buildings.push_back(b1);
    buildings.push_back(b2);
    buildings.push_back(b3);

    people.clear();
    for (int i = 0; i < 42; i++) {
        int bIdx = i % NUM_BUILDINGS;
        float startX = -14.0f + (rand() % 280) / 10.0f;
        float startZ = -2.65f;
        int dest = 2 + (rand() % (NUM_FLOORS - 1));
        float r = 0.20f + (rand() % 75) / 100.0f;
        float g = 0.20f + (rand() % 75) / 100.0f;
        float b = 0.20f + (rand() % 75) / 100.0f;
        people.push_back({ startX, 0.0f, startZ, buildings[bIdx].x, buildings[bIdx].z + 1.1f, bIdx, 1, dest, 0, r, g, b, (float)i, 0.0f, 0, -1, false });
        if(i<28){Person& p=people.back();p.toCampus=true;p.state=7;p.x=34.f+(i%9)*2.7f;p.z=21.9f+(i%3)*.45f;queueTarget(p,i);}
    }

    initRoute();buses.clear();
    Bus a={0,0,.17f,stopDistance[1],0,230,1}; locateBus(a);buses.push_back(a);
    Bus b={0,0,.17f,stopDistance[0],0,230,0}; locateBus(b);buses.push_back(b);
    highwayCars.clear();
    for(int lane=0;lane<4;lane++)for(int i=0;i<8;i++)highwayCars.push_back({-85.f+i*23.f+lane*3.f,34.f+(lane-1.5f)*1.65f,(lane<2?.23f:-.23f),.22f+.16f*(i%4),.24f+.10f*(lane%3),.35f+.13f*(i%3)});
    cars.clear(); // The dedicated campus loop is reserved for shuttles; public traffic uses the highway.

}

// --- LIGHTING ---
void setupLighting() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    GLfloat lightPos[] = { 16.0f, 28.0f, 20.0f, 1.0f };
    GLfloat ambientLight[] = { 0.42f, 0.44f, 0.48f, 1.0f };
    GLfloat diffuseLight[] = { 0.95f, 0.94f, 0.90f, 1.0f };

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambientLight);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuseLight);
}

// --- FAST, SMOOTH 3D TREE ---
// Reusable procedural geometry; no external textures or assets.
void box3(float x,float y,float z,float w,float h,float d,float r,float g,float b){
 glColor3f(r,g,b); glPushMatrix(); glTranslatef(x,y,z); glScalef(w,h,d); glutSolidCube(1); glPopMatrix();
}
void ellipsoid(float x,float y,float z,float a,float b,float c,float r,float g,float blue,int detail=12){
 glColor3f(r,g,blue); glPushMatrix(); glTranslatef(x,y,z); glScalef(a,b,c); glutSolidSphere(1,graphicsQuality==0?6:graphicsQuality==1?std::min(detail,10):detail,graphicsQuality==0?4:graphicsQuality==1?6:8); glPopMatrix();
}
void branch(float x,float y,float z,float dx,float dy,float dz,float radius){
 float length=sqrtf(dx*dx+dy*dy+dz*dz); if(length<0.001f)return;
 glPushMatrix(); glTranslatef(x,y,z); float cosine=dz/length; if(cosine>1)cosine=1;if(cosine< -1)cosine=-1;
 if(fabs(dx)+fabs(dy)>0.001f)glRotatef(acosf(cosine)*57.29578f,-dy,dx,0);else if(dz<0)glRotatef(180,1,0,0);
 static GLUquadric* q=gluNewQuadric(); glColor3f(.36f,.23f,.13f); gluCylinder(q,radius,radius*.45f,length,graphicsQuality==0?5:graphicsQuality==1?7:10,1); glPopMatrix();
}
void drawTree(float x,float z,float scale=1.0f){
 glPushMatrix();glTranslatef(x,0,z);glScalef(scale,scale,scale);
 branch(0,0,0,0,1.8f,0,.14f);
 for(int k=0;k<(graphicsQuality==2?7:graphicsQuality==1?5:3);k++){
 float a=k*2.39996f;float dx=cosf(a)*.65f,dz=sinf(a)*.65f;float y=1.25f+.12f*(k%3);
 branch(0,y,0,dx,.65f,dz,.065f);
 for(int j=0;j<(graphicsQuality==2?4:graphicsQuality==1?2:1);j++){float t=a+j*1.57f;float green=.30f+.055f*((k+j)%4);
 ellipsoid(dx+cosf(t)*.28f,y+.72f+.12f*(j%2),dz+sinf(t)*.28f,.48f,.43f,.48f,.09f+.02f*(j%3),green,.12f);
 }
 }
 ellipsoid(0,2.35f,0,.65f,.65f,.62f,.19f,.48f,.14f);glPopMatrix();
}
void shadow(float x,float z,float rx,float rz){
 glDisable(GL_LIGHTING);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
 glBegin(GL_TRIANGLE_FAN);glColor4f(.04f,.09f,.03f,.23f);glVertex3f(x,.025f,z);glColor4f(.04f,.09f,.03f,0);
 for(int i=0;i<=32;i++){float a=i*6.283185f/32;glVertex3f(x+rx*cosf(a),.025f,z+rz*sinf(a));}glEnd();glDepthMask(GL_TRUE);glDisable(GL_BLEND);glEnable(GL_LIGHTING);
}
void drawSky(){
 float t=glutGet(GLUT_ELAPSED_TIME)*.001f;
 glDisable(GL_LIGHTING);glDepthMask(GL_FALSE);
 glBegin(GL_QUAD_STRIP);for(int i=0;i<=64;i++){float a=i*6.283185f/64;glColor3f(.72f,.86f,.96f);glVertex3f(180*cosf(a),-3,180*sinf(a));glColor3f(.25f,.57f,.88f);glVertex3f(180*cosf(a),65,180*sinf(a));}glEnd();
 glDepthMask(GL_TRUE);
 for(int i=0;i<8;i++){float x=fmodf(i*19.0f+t*.35f,160)-60;float z=-24-8*(i%3);float y=12+3*(i%3);
 for(int j=0;j<6;j++)ellipsoid(x+j*1.15f,y+.55f*sinf(j*1.4f),z+.4f*cosf(j),1.7f, .65f+.25f*(j%3),1.1f,.94f,.96f,1,14);}
 for(int i=0;i<10;i++){float x=fmodf(t*2.1f+i*1.7f,62)-31;float y=9.5f+.4f*sinf(t+i)+.35f*(i%3);float z=-10-i*.7f;float flap=.27f*sinf(t*8+i);
 glColor3f(.15f,.19f,.23f);glBegin(GL_TRIANGLES);glVertex3f(x,y,z);glVertex3f(x-.65f,y+flap,z+.12f);glVertex3f(x-.12f,y-.04f,z+.22f);glVertex3f(x,y,z);glVertex3f(x+.65f,y+flap,z+.12f);glVertex3f(x+.12f,y-.04f,z+.22f);glEnd();}
 glEnable(GL_LIGHTING);
}
void bench(float x,float z){
 box3(x,.28f,z,1.25f,.09f,.42f,.49f,.27f,.13f);box3(x,.53f,z-.19f,1.25f,.25f,.07f,.49f,.27f,.13f);
 for(int i=-1;i<=1;i+=2)box3(x+i*.48f,.14f,z,.09f,.28f,.32f,.18f,.2f,.21f);
}
void lamp(float x,float z){branch(x,0,z,0,2.2f,0,.055f);box3(x,2.22f,z,.45f,.10f,.22f,.16f,.19f,.21f);ellipsoid(x,2.16f,z,.17f,.07f,.09f,1,.93f,.65f);}
void campusBlock(float x,float z,float w,float d,int floors,const string& name){
 float h=floors*.9f;box3(x,h/2,z,w,h,d,.85f,.78f,.65f);
 for(int f=0;f<floors;f++){float y=f*.9f;box3(x,y+.08f,z,w+.12f,.12f,d+.12f,.65f,.39f,.29f);
 for(float a=-w/2+.45f;a<w/2-.2f;a+=.75f){box3(x+a,y+.51f,z+d/2+.015f,.52f,.52f,.04f,.18f,.35f,.45f);box3(x+a,y+.51f,z+d/2+.045f,.035f,.52f,.025f,.85f,.87f,.83f);}}
 box3(x,h+.07f,z,w+.25f,.14f,d+.25f,.68f,.36f,.26f);box3(x,.43f,z+d/2+.035f,.75f,.8f,.07f,.23f,.27f,.3f);
 glDisable(GL_LIGHTING);glColor3f(1,1,1);drawText3D(x-w*.35f,h+.25f,z+d/2,name);glEnable(GL_LIGHTING);
}



// --- DRAW SUBURBAN FAMILY HOME ---
void drawHouse(float x, float z, float r, float g, float b) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    glPushMatrix();
        glTranslatef(0.0f, 0.65f, 0.0f);
        glScalef(2.4f, 1.3f, 2.0f);
        glColor3f(r, g, b);
        glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
        glTranslatef(0.0f, 1.55f, 0.0f);
        glScalef(2.6f, 0.55f, 2.2f);
        glColor3f(0.65f, 0.22f, 0.18f);
        glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
        glTranslatef(0.0f, 0.42f, -1.01f);
        glScalef(0.42f, 0.82f, 0.05f);
        glColor3f(0.35f, 0.20f, 0.10f);
        glutSolidCube(1.0f);
    glPopMatrix();

    glDisable(GL_LIGHTING);
    glColor3f(0.95f, 0.90f, 0.55f);
    glPushMatrix();
        glTranslatef(-0.65f, 0.72f, -1.01f);
        glScalef(0.42f, 0.42f, 0.05f);
        glutSolidCube(1.0f);
    glPopMatrix();
    glPushMatrix();
        glTranslatef(0.65f, 0.72f, -1.01f);
        glScalef(0.42f, 0.42f, 0.05f);
        glutSolidCube(1.0f);
    glPopMatrix();
    glEnable(GL_LIGHTING);

    glPopMatrix();
}

// --- FAST, SMOOTH ANIMATED 3D PERSON ---
void drawPerson(const Person& p) {
    glPushMatrix();
    glTranslatef(p.x, p.y, p.z);

    if (p.state == 1) {
        glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
    } else if (p.state == 0 || p.state == 2 || p.state == 4 || p.state == 6 || p.state == 7 || p.state == 9 || p.state == 11 || p.state == 12 || p.state == 13 || p.state == 14 || (p.state == 15 && p.classTimer<2)) {
        float dx = p.targetX - p.x;
        float dz = p.targetZ - p.z;
        if (fabs(dx) > 0.01f || fabs(dz) > 0.01f) {
            float angle = atan2f(dx, dz) * 180.0f / 3.14159f;
            glRotatef(angle, 0.0f, 1.0f, 0.0f);
        }
    }

    bool walking = (p.state == 0 || p.state == 2 || p.state == 4 || p.state == 6 || p.state == 7 || p.state == 9 || p.state == 11 || p.state == 12 || p.state == 13 || p.state == 14 || (p.state == 15 && p.classTimer<2));
    float legSwing = walking ? sinf(p.walkPhase) * 28.0f : 0.0f;

    // Head
    glPushMatrix();
        glTranslatef(0.0f, 0.66f, 0.0f);
        glScalef(0.075f, 0.085f, 0.075f);
        glColor3f(0.78f, 0.56f, 0.39f);
        glutSolidSphere(1,graphicsQuality==2?12:8,graphicsQuality==2?8:5);
    glPopMatrix();

    ellipsoid(0,.705f,-.012f,.077f,.045f,.077f,.12f,.09f,.07f);
    box3(0,.43f,-.088f,.17f,.22f,.10f,.16f,.21f,.27f); // student backpack
    // Torso
    glPushMatrix();
        glTranslatef(0.0f, 0.43f, 0.0f);
        glScalef(0.20f, 0.28f, 0.11f);
        glColor3f(p.r, p.g, p.b);
        glutSolidCube(1.0f);
    glPopMatrix();

    // Legs
    glColor3f(0.16f, 0.20f, 0.30f);
    glPushMatrix();
        glTranslatef(-0.05f, 0.28f, 0.0f);
        glRotatef(legSwing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.14f, 0.0f);
        glScalef(0.07f, 0.28f, 0.08f);
        glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
        glTranslatef(0.05f, 0.28f, 0.0f);
        glRotatef(-legSwing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.14f, 0.0f);
        glScalef(0.07f, 0.28f, 0.08f);
        glutSolidCube(1.0f);
    glPopMatrix();

    // Arms
    glColor3f(p.r, p.g, p.b);
    glPushMatrix();
        glTranslatef(-0.13f, 0.54f, 0.0f);
        glRotatef(-legSwing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.11f, 0.0f);
        glScalef(0.05f, 0.22f, 0.05f);
        glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
        glTranslatef(0.13f, 0.54f, 0.0f);
        if (p.armRaise > 0.01f) glRotatef(-p.armRaise * 95.0f, 1.0f, 0.0f, 0.0f);
        else glRotatef(legSwing, 1.0f, 0.0f, 0.0f);
glTranslatef(0.0f, -0.11f, 0.0f);
glScalef(0.05f, 0.22f, 0.05f);
glutSolidCube(1.0f);
glPopMatrix();
glPopMatrix();
}
// --- DRAW 3D CAR ---
void drawCar(const Car& c) {
glPushMatrix();
glTranslatef(c.x, 0.0f, c.z);
if (c.speedX < 0.0f) glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
glPushMatrix();
glTranslatef(0.0f, 0.25f, 0.0f);
glScalef(1.45f, 0.32f, 0.72f);
glColor3f(c.r, c.g, c.b);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(-0.1f, 0.49f, 0.0f);
glScalef(0.82f, 0.24f, 0.62f);
glColor3f(c.r * 0.82f, c.g * 0.82f, c.b * 0.82f);
glutSolidCube(1.0f);
glPopMatrix();
glColor3f(0.1f, 0.1f, 0.12f);
float wx[2] = { -0.42f, 0.42f };
float wz[2] = { -0.36f, 0.36f };
for (int i = 0; i < 2; i++) {
for (int j = 0; j < 2; j++) {
glPushMatrix();
glTranslatef(wx[i], 0.12f, wz[j]);
glutSolidTorus(.035f,.087f,graphicsQuality==2?8:5,graphicsQuality==2?14:8);
glPopMatrix();
}
}
box3(-.1f,.49f,.32f,.72f,.17f,.025f,.19f,.34f,.43f);box3(-.1f,.49f,-.32f,.72f,.17f,.025f,.19f,.34f,.43f);box3(.73f,.27f,.25f,.035f,.10f,.13f,1,.94f,.75f);box3(.73f,.27f,-.25f,.035f,.10f,.13f,1,.94f,.75f);
glPopMatrix();
}

// --- FURNISHED CLASSROOMS (two wings, central elevator and corridor) ---
void desk(float x,float y,float z,bool occupied,int variant){
 box3(x,y+.28f,z,.52f,.045f,.32f,.57f,.36f,.19f);
 for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2)box3(x+a*.21f,y+.14f,z+b*.12f,.035f,.28f,.035f,.19f,.22f,.23f);
 box3(x,y+.15f,z+.29f,.28f,.045f,.25f,.20f,.38f,.43f);
 box3(x,y+.29f,z+.41f,.28f,.25f,.045f,.20f,.38f,.43f);
 for(int a=-1;a<=1;a+=2)box3(x+a*.10f,y+.07f,z+.29f,.035f,.14f,.15f,.20f,.22f,.23f);
 box3(x-.09f,y+.31f,z,.17f,.014f,.12f,.87f,.89f,.80f);
 if(occupied){ellipsoid(x,y+.54f,z+.30f,.068f,.082f,.065f,.72f,.50f,.35f,8);ellipsoid(x,y+.585f,z+.30f,.069f,.041f,.066f,.10f,.08f,.06f,8);box3(x,y+.37f,z+.30f,.15f,.23f,.10f,.24f+.12f*(variant%4),.32f,.48f);}
}
void classroom(float y,int side,int floor,bool library){
 float cx=side*2.0f;
 // Rear wall, side partition, lighting, windows and teaching board.
 box3(cx,y+.47f,-1.30f,2.52f,.91f,.055f,.88f,.85f,.76f);
 box3(cx,y+.59f,-1.25f,1.60f,.45f,.035f,.17f,.29f,.25f);
 box3(cx,y+.34f,-1.22f,1.67f,.025f,.10f,.61f,.55f,.43f);
 box3(side*3.25f,y+.47f,-.36f,.075f,.91f,1.88f,.84f,.80f,.70f);
 box3(side*.74f,y+.47f,-.37f,.07f,.91f,1.88f,.82f,.79f,.72f);
 box3(cx,y+.92f,-.25f,1.70f,.035f,.10f,.97f,.98f,.90f);
 // A clear 0.65-unit corridor along the front connects every room to the lift.
 if(library){for(int row=0;row<2;row++){float xx=cx-.55f+row*1.1f;box3(xx,y+.40f,-.70f,.52f,.78f,.23f,.45f,.29f,.17f);for(int shelf=0;shelf<3;shelf++)for(int j=0;j<5;j++)box3(xx-.19f+j*.09f,y+.16f+shelf*.24f,-.54f,.064f,.16f,.09f,.18f+.11f*(j%4),.27f+.06f*shelf,.48f-.06f*j);desk(xx,y,.05f,(floor+row)%3==0,row);}}
 else{for(int row=0;row<2;row++)for(int col=0;col<2;col++)desk(cx-.55f+col*1.1f,y,-.52f+row*.76f,(floor+col+row+side+3)%4==0,col+row+floor);
 box3(cx,y+.27f,-1.02f,.65f,.045f,.24f,.55f,.35f,.21f);}
 glDisable(GL_LIGHTING);glColor3f(.91f,.93f,.84f);drawText3D(cx-.63f,y+.61f,-1.215f,library?"READING ROOM":"LECTURE ROOM");glColor3f(.16f,.25f,.28f);drawText3D(cx-.55f,y+.88f,1.76f,(library?"LIB ":"ROOM ")+to_string(floor*100+(side<0?1:2)));glEnable(GL_LIGHTING);
}
void wheel(float x,float y,float z,float radius){glPushMatrix();glTranslatef(x,y,z);glColor3f(.075f,.079f,.085f);glutSolidTorus(radius*.30f,radius*.70f,graphicsQuality==2?8:5,graphicsQuality==2?18:10);glColor3f(.61f,.65f,.67f);static GLUquadric* q=gluNewQuadric();gluDisk(q,0,radius*.48f,16,1);glPopMatrix();}
void drawBus(const Bus& b){
 glPushMatrix();glTranslatef(b.x,.04f,b.z);glRotatef(b.heading,0,1,0);
 box3(0,.56f,0,2.75f,.76f,.82f,.93f,.71f,.14f);box3(.02f,.98f,0,2.68f,.11f,.83f,.96f,.83f,.32f);
 box3(1.39f,.74f,0,.035f,.40f,.73f,.20f,.38f,.47f);box3(-1.39f,.75f,0,.035f,.35f,.70f,.20f,.34f,.43f);
 for(int side=-1;side<=1;side+=2){for(int i=0;i<5;i++)box3(-1.06f+i*.45f,.77f,side*.423f,.37f,.32f,.024f,.23f,.43f,.53f);box3(0,.44f,side*.425f,2.7f,.07f,.025f,.18f,.23f,.25f);wheel(-.88f,.21f,side*.43f,.22f);wheel(.85f,.21f,side*.43f,.22f);box3(1.42f,.38f,side*.28f,.04f,.13f,.16f,1,.94f,.71f);box3(-1.42f,.38f,side*.28f,.04f,.13f,.13f,.82f,.12f,.08f);}
 box3(1.05f,.51f,.43f,.28f,.65f,.032f,.29f,.34f,.34f);if(b.wait>0)box3(1.22f,.51f,.50f,.035f,.65f,.25f,.35f,.42f,.44f);
 glDisable(GL_LIGHTING);glColor3f(.10f,.15f,.17f);if(camDistance<40 || cameraMode==1)drawText3D(-.77f,.52f,.445f,"CAMPUS SHUTTLE");glEnable(GL_LIGHTING);glPopMatrix();
}
void fieldLine(float x1,float z1,float x2,float z2){glBegin(GL_LINES);glVertex3f(x1,.095f,z1);glVertex3f(x2,.095f,z2);glEnd();}
void fieldRect(float x1,float z1,float x2,float z2){fieldLine(x1,z1,x2,z1);fieldLine(x2,z1,x2,z2);fieldLine(x2,z2,x1,z2);fieldLine(x1,z2,x1,z1);}
void footballField(float x,float z,float w,float d,bool mainPitch,bool animated){
 if(!animated){
 box3(x,.005f,z,w+1,.06f,d+1,.25f,.35f,.22f);
 for(int i=0;i<12;i++)box3(x-w/2+(i+.5f)*w/12,.046f,z,w/12,.035f,d,.17f+.025f*(i%2),.44f+.055f*(i%2),.18f);
 float a=x-w*.47f,b=x+w*.47f,c=z-d*.46f,e=z+d*.46f;
 glDisable(GL_LIGHTING);glColor3f(.95f,.97f,.91f);glLineWidth(1.6f);fieldRect(a,c,b,e);fieldLine(x,c,x,e);
 glBegin(GL_LINE_LOOP);for(int i=0;i<48;i++){float t=i*6.283185f/48;glVertex3f(x+cosf(t)*d*.18f,.095f,z+sinf(t)*d*.18f);}glEnd();
 for(int side=-1;side<=1;side+=2){float gx=x+side*w*.47f;fieldRect(gx,z-d*.28f,gx-side*w*.16f,z+d*.28f);fieldRect(gx,z-d*.14f,gx-side*w*.06f,z+d*.14f);}
 glEnable(GL_LIGHTING);
 for(int side=-1;side<=1;side+=2){float gx=x+side*w*.47f, gz=d*.105f, h=.60f, back=gx+side*.34f;for(int k=-1;k<=1;k+=2)box3(gx,h/2+.065f,z+k*gz,.045f,h,.045f,.94f,.95f,.92f);box3(gx,h+.065f,z,.045f,.045f,gz*2,.94f,.95f,.92f);
 glDisable(GL_LIGHTING);glColor3f(.78f,.83f,.80f);glLineWidth(1);glBegin(GL_LINES);for(int j=0;j<=12;j++){float zz=z-gz+2*gz*j/12;glVertex3f(gx,h+.065f,zz);glVertex3f(back,.065f,zz);}for(int j=0;j<=5;j++){float q=j/5.f;glVertex3f(gx+(back-gx)*q,h*(1-q)+.065f,z-gz);glVertex3f(gx+(back-gx)*q,h*(1-q)+.065f,z+gz);}glEnd();glEnable(GL_LIGHTING);}
 return; }
 float t=glutGet(GLUT_ELAPSED_TIME)*.001f;
 for(int i=0;i<(mainPitch?10:6);i++){Person p={};p.x=x+cosf(t*.42f+i*2.2f)*w*.36f;p.z=z+sinf(t*.53f+i*1.7f)*d*.34f;p.y=.07f;p.targetX=x+cosf(t*.42f+i*2.2f+.1f)*w*.36f;p.targetZ=z+sinf(t*.53f+i*1.7f+.1f)*d*.34f;p.state=0;p.walkPhase=t*7+i;p.r=i%2?.80f:.13f;p.g=i%2?.20f:.48f;p.b=i%2?.12f:.85f;drawPerson(p);}
 float bx=x+sinf(t*.65f)*w*.30f,bz=z+cosf(t*.82f)*d*.30f;ellipsoid(bx,.17f,bz,.085f,.085f,.085f,.96f,.96f,.94f,12);
 glDisable(GL_LIGHTING);glColor3f(1,1,1);drawText3D(x-w*.30f,.18f,z+d*.53f,mainPitch?"FOOTBALL FIELD":"PRACTICE FIELD");glEnable(GL_LIGHTING);
}
// -----------------------------------------------------------------------------
// CONNECTED CAMPUS AND NEARBY TOWN: no campus structure behind the main blocks.
// -----------------------------------------------------------------------------
void drawHighway(bool animated){
 if(!animated){
 box3(10,.005f,34,200,.07f,7.6f,.19f,.21f,.23f);
 box3(10,.12f,34,200,.23f,.32f,.61f,.63f,.61f);
 for(int side=-1;side<=1;side+=2){
  box3(10,.048f,34+side*3.5f,200,.014f,.08f,.93f,.91f,.79f);
  for(int x=-89;x<110;x+=3)box3(x,.05f,34+side*1.65f,1.5f,.012f,.065f,.95f,.95f,.91f);
  if(side>0)box3(10,.10f,38,200,.15f,.65f,.67f,.66f,.60f);else{box3(-15.8f,.10f,30,148.4f,.15f,.65f,.67f,.66f,.60f);box3(85.8f,.10f,30,48.4f,.15f,.65f,.67f,.66f,.60f);}
 }
 // Access spur meets the outer highway at a T-junction; no artificial bus dead end.
 box3(60,.005f,28.4f,3.1f,.06f,5.6f,.21f,.23f,.25f);
 for(int j=0;j<3;j++)box3(60,.049f,27+j*1.1f,.065f,.012f,.55f,.95f,.85f,.38f);
 // Leave a curb opening at the access junction (curb is interrupted in the mesh below).
 for(int x=-60;x<=90;x+=10){lamp(x,29.5f);lamp(x,38.5f);}
 return; }
 for(const Car& c:highwayCars){if(graphicsQuality!=0)shadow(c.x,c.z,.85f,.45f);drawCar(c);}
}
void drawLoopRoad(){
 // Draw a broad road from exactly the same route points used to move the buses.
 // Smooth quarter-circle corners; road geometry and vehicle path cannot diverge.
 glColor3f(.19f,.22f,.24f);glNormal3f(0,1,0);glBegin(GL_QUAD_STRIP);
 for(size_t i=0;i<route.size();i++){
  size_t k=i==route.size()-1?0:i;
  size_t prev=k==0?route.size()-2:k-1,next=k+1;
  float dx=route[next].x-route[prev].x,dz=route[next].z-route[prev].z,len=sqrtf(dx*dx+dz*dz);
  float nx=-dz/len,nz=dx/len;
  glVertex3f(route[i].x+1.65f*nx,.035f,route[i].z+1.65f*nz);
  glVertex3f(route[i].x-1.65f*nx,.035f,route[i].z-1.65f*nz);
 }glEnd();
 glDisable(GL_LIGHTING);glColor3f(.88f,.88f,.80f);glLineWidth(1.5f);
 for(int side=-1;side<=1;side+=2){glBegin(GL_LINE_STRIP);
  for(size_t i=0;i<route.size();i++){size_t k=i==route.size()-1?0:i;size_t prev=k==0?route.size()-2:k-1,next=k+1;float dx=route[next].x-route[prev].x,dz=route[next].z-route[prev].z,len=sqrtf(dx*dx+dz*dz);glVertex3f(route[i].x-side*1.46f*dz/len,.042f,route[i].z+side*1.46f*dx/len);}glEnd();
 }glEnable(GL_LIGHTING);
 // Clear zebra crossings link the bus stop to the academic buildings.
 for(int i=0;i<9;i++)box3(-.92f+i*.23f,.048f,-.6f,.12f,.012f,2.85f,.95f,.95f,.88f);
 for(int x=-24;x<=60;x+=7){if(x<1||x>10)lamp(x,1.75f);}
}
void busShelter(float x,float z,const string& name){
 box3(x,.065f,z,5.0f,.11f,1.4f,.77f,.75f,.67f);
 for(int side=-1;side<=1;side+=2)box3(x+side*2.2f,.8f,z+.55f,.085f,1.5f,.085f,.20f,.27f,.29f);
 box3(x,1.55f,z+.12f,4.85f,.12f,1.28f,.18f,.36f,.37f);
 bench(x-1.25f,z+.35f);bench(x+1.15f,z+.35f);
 box3(x,1.64f,z+.6f,4.7f,.35f,.08f,.12f,.26f,.29f);
 glDisable(GL_LIGHTING);glColor3f(1,1,1);drawText3D(x-1.8f,1.60f,z+.65f,name);glEnable(GL_LIGHTING);
}
void townHome(float x,float z,int variant){
 float r=.82f+.04f*(variant%3),g=.71f+.05f*(variant%4),b=.61f+.06f*(variant%3);
 box3(x,.65f,z,4.1f,1.30f,3.0f,r,g,b);
 // Sloped roof with two gables.
 glColor3f(.52f,.24f,.17f);glBegin(GL_TRIANGLES);glNormal3f(0,0,1);glVertex3f(x-2.2f,1.3f,z+1.6f);glVertex3f(x+2.2f,1.3f,z+1.6f);glVertex3f(x,2.1f,z+1.6f);glNormal3f(0,0,-1);glVertex3f(x+2.2f,1.3f,z-1.6f);glVertex3f(x-2.2f,1.3f,z-1.6f);glVertex3f(x,2.1f,z-1.6f);glEnd();
 for(int side=-1;side<=1;side+=2){glColor3f(.52f,.24f,.17f);glBegin(GL_QUADS);glNormal3f(side*.34f,.94f,0);glVertex3f(x,2.1f,z-1.6f);glVertex3f(x,2.1f,z+1.6f);glVertex3f(x+side*2.2f,1.3f,z+1.6f);glVertex3f(x+side*2.2f,1.3f,z-1.6f);glEnd();box3(x+side*1.2f,.82f,z+1.52f,.75f,.55f,.045f,.24f,.42f,.50f);box3(x+side*1.2f,.82f,z+1.55f,.05f,.55f,.025f,.93f,.91f,.84f);}
 box3(x,.47f,z+1.53f,.62f,.94f,.06f,.38f,.24f,.15f);box3(x,.045f,z+2.04f,1.0f,.09f,1.1f,.70f,.67f,.58f);
}
void drawNearbyTown(){
 // Real neighborhood: homes, market, shops, footpaths and a public stop.
 box3(47,.006f,12.6f,33,.065f,22,.51f,.61f,.35f);
 box3(47,.048f,22.15f,32,.07f,2.0f,.76f,.73f,.64f);
 for(int i=0;i<4;i++){float x=34+i*8;box3(x+3.4f,.04f,12.4f,1.1f,.06f,18,.76f,.74f,.66f);townHome(x,5,i);townHome(x,13,i+4);townHome(x,19,i+8);}
 campusBlock(39,9,5,2.6f,1,"LOCAL MARKET");campusBlock(55,9,5,2.6f,1,"GROCERY & CAFE");
 for(int i=0;i<5;i++){float x=32+i*6.4f;drawTree(x,2.8f,.9f);if(i!=2)drawTree(x,16,0.76f);lamp(x,23.05f);}
 busShelter(44,23.6f,"TOWN SHUTTLE STOP");
 box3(48,1.2f,2.7f,8,.75f,.16f,.12f,.30f,.25f);glDisable(GL_LIGHTING);glColor3f(1,1,1);drawText3D(45.6f,1.18f,2.8f,"NEARBY TOWN");glEnable(GL_LIGHTING);
}
// Irregular, smoothly shaded terrain generated from a radial height function.
float hillHeight(float dx,float dz,float rx,float rz,float h){
 float q=sqrtf(dx*dx/(rx*rx)+dz*dz/(rz*rz));
 if(q>=1.f)return 0.f;
 float a=atan2f(dz/rz,dx/rx);
 return h*powf(1-q*q,2.0f)*(1+.13f*q*sinf(5*a)+.10f*q*cosf(3*a));
}
void hillVertex(float x,float z,float dx,float dz,float rx,float rz,float h){
 float y=hillHeight(dx,dz,rx,rz,h), e=.08f;
 float nx=hillHeight(dx-e,dz,rx,rz,h)-hillHeight(dx+e,dz,rx,rz,h);
 float nz=hillHeight(dx,dz-e,rx,rz,h)-hillHeight(dx,dz+e,rx,rz,h);
 glNormal3f(nx,2*e,nz);
 float q=y/h, var=.018f*sinf(dx*.7f+dz*.3f);
 glColor3f(.22f+.10f*q+var,.38f+.17f*q+var,.15f+.08f*q);
 glVertex3f(x+dx,y-.025f,z+dz);
}
void drawHill(float x,float z,float rx,float rz,float h,int seed){
 const int rings=graphicsQuality==2?18:graphicsQuality==1?12:8,segments=graphicsQuality==2?64:graphicsQuality==1?36:24;
 for(int r=0;r<rings;r++){glBegin(GL_QUAD_STRIP);for(int j=0;j<=segments;j++){
  float a=j*6.2831853f/segments;
  for(int k=0;k<2;k++){float t=(r+k)/(float)rings;hillVertex(x,z,rx*t*cosf(a),rz*t*sinf(a),rx,rz,h);}
 }glEnd();}
 // Deterministic tree positions: no rand() calls during drawing.
 for(int i=0;i<12;i++){float a=i*2.399963f+seed*.81f, t=.22f+.55f*((i*7+seed)%11)/10.f;float dx=rx*t*cosf(a),dz=rz*t*sinf(a);
  glPushMatrix();glTranslatef(0,hillHeight(dx,dz,rx,rz,h)-.02f,0);drawTree(x+dx,z+dz,.62f+.13f*(i%3));glPopMatrix();}
}
float lakeEdge(float a){return 1+.075f*sinf(3*a)+.045f*cosf(5*a)+.025f*sinf(9*a);}
void lakeRingVertex(float x,float z,float rx,float rz,float a,float r,float y){float d=lakeEdge(a)*r;glVertex3f(x+rx*d*cosf(a),y,z+rz*d*sinf(a));}
void drawLake(float x,float z,float rx,float rz,const string& name,bool animated){
 const int n=graphicsQuality==2?100:graphicsQuality==1?64:40;
 if(!animated){
 // Broad irregular grassy bank, ochre shoreline, and a blue water surface.
 glDisable(GL_LIGHTING);
 glBegin(GL_QUAD_STRIP);for(int i=0;i<=n;i++){float a=i*6.2831853f/n;glColor3f(.30f,.49f,.21f);lakeRingVertex(x,z,rx,rz,a,1.12f,.002f);glColor3f(.63f,.61f,.40f);lakeRingVertex(x,z,rx,rz,a,1.0f,.045f);}glEnd();
 glBegin(GL_TRIANGLE_FAN);glColor3f(.075f,.33f,.48f);glVertex3f(x,.047f,z);for(int i=0;i<=n;i++){float a=i*6.2831853f/n;glColor3f(.22f,.55f,.57f);lakeRingVertex(x,z,rx,rz,a,1.0f,.047f);}glEnd();
 glEnable(GL_LIGHTING);
 // Stones, reeds and small trees along the irregular bank.
 for(int i=0;i<38;i++){float a=i*2.399963f, r=lakeEdge(a)*(1.025f+.025f*(i%3));float px=x+rx*r*cosf(a),pz=z+rz*r*sinf(a);if(i%3==0)ellipsoid(px,.12f,pz,.24f+.12f*(i%2),.14f,.22f,.46f,.48f,.43f);else{for(int j=0;j<3;j++){float h=.22f+.10f*((i+j)%3);glDisable(GL_LIGHTING);glColor3f(.30f,.42f,.13f);glBegin(GL_TRIANGLES);glVertex3f(px+j*.07f-.025f,.025f,pz);glVertex3f(px+j*.07f+.025f,.025f,pz);glVertex3f(px+j*.09f,h,pz+.08f);glEnd();glEnable(GL_LIGHTING);}}}
 // Viewing deck and lakeside seating (on the shore, never over the bus road).
 float dz=z+rz*1.03f;box3(x,.14f,dz,3.6f,.20f,1.25f,.53f,.34f,.19f);
 for(int i=0;i<12;i++)box3(x-1.65f+i*.30f,.25f,dz,.022f,.015f,1.23f,.32f,.22f,.13f);
 bench(x,dz+.35f);
 glDisable(GL_LIGHTING);glColor3f(.94f,.97f,.95f);drawText3D(x-1.2f,.45f,dz+.65f,name);glEnable(GL_LIGHTING);
 return; }
 float t=glutGet(GLUT_ELAPSED_TIME)*.001f;glDisable(GL_LIGHTING);
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);glLineWidth(1);
 for(int i=0;i<(graphicsQuality==2?45:graphicsQuality==1?22:10);i++){float a=i*2.399963f,r=.18f+.65f*((i*7)%19)/18.f;float cx=x+rx*r*cosf(a),cz=z+rz*r*sinf(a);float len=.45f+.65f*(.5f+.5f*sinf(t*.9f+i));glColor4f(.73f,.91f,.93f,.15f+.12f*(.5f+.5f*sinf(t+i)));glBegin(GL_LINE_STRIP);for(int j=0;j<=6;j++){float u=j/6.f;glVertex3f(cx+len*(u-.5f),.055f,cz+.045f*sinf(u*6.283f+t+i));}glEnd();}
 glDepthMask(GL_TRUE);glDisable(GL_BLEND);glEnable(GL_LIGHTING);
}
void drawNaturalSurroundings(){
 // West and east lakes are outside the loop road; nothing blocks campus access.
 drawLake(-43,12,10,10,"CAMPUS LAKE",false);drawLake(81,13,9.5f,10.5f,"TOWN LAKE",false);
 drawHill(-57,-17,17,18,10,1);drawHill(-39,-26,14,15,8,2);
 drawHill(82,-18,13,17,11,3);drawHill(101,8,13,23,9,4);
 drawHill(-72,11,13,19,8,5);drawHill(66,-25,16,15,9,6);
 for(int i=0;i<7;i++){drawTree(-32-i*3.1f,23.8f,.8f);drawTree(70+i*3.1f,25.6f,.85f);}
}
void drawStaticCampus(){
 box3(12,-.30f,9,360,.25f,310,.30f,.49f,.21f);
 box3(12,-.16f,9,212,.25f,118,.30f,.49f,.21f);
 drawNaturalSurroundings();
 // The seven-story blocks form the back boundary, all other landmarks are in front.
 box3(0,-.015f,-6.5f,34,.06f,7.5f,.74f,.72f,.65f);
 box3(0,.04f,-2.65f,52,.10f,1.0f,.77f,.74f,.66f);
 box3(0,.04f,1.7f,52,.10f,1.0f,.77f,.74f,.66f);
 for(const SmartBuilding& b:buildings)box3(b.x,.02f,-3.6f,2.2f,.07f,2.6f,.77f,.74f,.66f);
 box3(0,.025f,5.1f,10,.08f,5.4f,.73f,.70f,.61f);
 box3(0,.026f,9.4f,2.0f,.07f,4.2f,.73f,.70f,.61f);
 // Pedestrian avenues to every major destination, separated from the shuttle road.
 box3(0,.018f,10.25f,42,.06f,1.1f,.73f,.71f,.62f);
 box3(-21,.018f,8.5f,1.2f,.06f,9,.73f,.71f,.62f);
 box3(21,.018f,8.5f,1.2f,.06f,9,.73f,.71f,.62f);
 box3(0,.018f,23.3f,49,.06f,1.1f,.73f,.71f,.62f);
 box3(10.6f,.018f,18.0f,1.0f,.06f,9.6f,.73f,.71f,.62f);
 box3(-20.4f,.018f,18.0f,1.0f,.06f,9.6f,.73f,.71f,.62f);

 // Central landscaped plaza and animated fountain.
 glPushMatrix();glTranslatef(0,.15f,4.8f);glRotatef(-90,1,0,0);static GLUquadric* q=gluNewQuadric();glColor3f(.76f,.75f,.69f);gluCylinder(q,1.65f,1.65f,.25f,40,1);glTranslatef(0,0,.24f);glColor3f(.20f,.66f,.82f);gluDisk(q,0,1.57f,40,1);glPopMatrix();
 ellipsoid(0,.47f,4.8f,.20f,.28f,.20f,.7f,.73f,.7f);

 campusBlock(-21,5,6,3,2,"CAFETERIA");campusBlock(21,5,6,3,2,"STUDENT CENTER");
 campusBlock(-22,12,6,3.5f,2,"ADMINISTRATION");campusBlock(22,12,6,3.5f,2,"ACADEMIC ANNEX");
 // Mosque in its own courtyard, clear of sports fields and the bus road.
 box3(16,.03f,20,9,.08f,7,.76f,.73f,.64f);box3(16,1.1f,20,5.2f,2.2f,3.5f,.88f,.84f,.72f);ellipsoid(16,2.25f,20,1.65f,1.05f,1.65f,.20f,.49f,.32f,24);
 for(int side=-1;side<=1;side+=2){float x=16+side*3.2f;branch(x,0,20,0,4.1f,0,.23f);ellipsoid(x,4.12f,20,.32f,.45f,.32f,.25f,.5f,.32f);}
 for(int i=0;i<3;i++)box3(14.5f+i*1.5f,.95f,21.77f,.55f,1.35f,.05f,.22f,.36f,.31f);
 glDisable(GL_LIGHTING);glColor3f(.16f,.22f,.18f);drawText3D(15.1f,1.95f,21.8f,"MOSQUE");glEnable(GL_LIGHTING);
 footballField(-11,17,14,8,true,false);footballField(4.5f,17,10,7,false,false);
 for(int side=-1;side<=1;side+=2){float x=side*9.8f;box3(x,.018f,6.8f,1.5f,.07f,10.8f,.73f,.71f,.62f);for(int j=0;j<3;j++){float z=3.6f+j*3.4f;shadow(x+side*1.8f,z,1.5f,.9f);drawTree(x+side*1.8f,z,1.0f+.13f*(j%2));bench(x-side*1.4f,z);lamp(x,z);}}
 for(int i=0;i<5;i++){drawTree(-26,4+i*4,1.1f);drawTree(26,4+i*4,1.1f);}
 drawNearbyTown();drawHighway(false);drawLoopRoad();busShelter(5,1.9f,"CAMPUS SHUTTLE STOP");
 // Gate spans the continuous road between town and campus, with open vehicle clearance.
 for(int side=-1;side<=1;side+=2)box3(28,1.55f,-.6f+side*2.05f,.55f,3.1f,.55f,.79f,.70f,.56f);
 box3(28,3.1f,-.6f,.55f,.5f,4.7f,.19f,.35f,.28f);
 box3(28,2.94f,1.84f,5.0f,.52f,.12f,.19f,.35f,.28f);glDisable(GL_LIGHTING);glColor3f(1,1,1);drawText3D(26.2f,2.92f,1.91f,"CAMPUS MAIN GATE");glEnable(GL_LIGHTING);
}
// Static terrain and architecture are compiled once per graphics setting.
// Dynamic vehicles, students, fountain, clouds and water remain live.
void drawTownEnvironment(){
 drawSky();
 if(cachedQuality!=graphicsQuality){
   if(sceneryCache)glDeleteLists(sceneryCache,1);
   sceneryCache=glGenLists(1);
   if(sceneryCache){glNewList(sceneryCache,GL_COMPILE);drawStaticCampus();glEndList();}
   cachedQuality=graphicsQuality;
 }
 if(sceneryCache)glCallList(sceneryCache);else drawStaticCampus();
 drawLake(-43,12,10,10,"CAMPUS LAKE",true);drawLake(81,13,9.5f,10.5f,"TOWN LAKE",true);
 footballField(-11,17,14,8,true,true);footballField(4.5f,17,10,7,false,true);
 drawHighway(true);
 float t=glutGet(GLUT_ELAPSED_TIME)*.001f;glDisable(GL_LIGHTING);glColor3f(.70f,.94f,1);glPointSize(3);glBegin(GL_POINTS);for(int k=0;k<12;k++)for(int j=0;j<10;j++){float u=fmodf(t*.8f+j*.1f,1);float a=k*6.283185f/12;glVertex3f(cosf(a)*u*1.35f,.45f+3.3f*u*(1-u),4.8f+sinf(a)*u*1.35f);}glEnd();glEnable(GL_LIGHTING);
 for(size_t i=0;i<buses.size();i++){const Bus& b=buses[i];shadow(b.x,b.z,1.5f,1.0f);drawBus(b);glDisable(GL_LIGHTING);glColor3f(.06f,.14f,.17f);if(camDistance<60 || cameraMode==1)drawText3D(b.x-.9f,1.35f,b.z,"BUS "+to_string(i+1)+" | "+to_string(busLoad(i))+"/10");glEnable(GL_LIGHTING);}
}

// --- DRAW AN INTERACTIVE 7-STORY BUILDING ---
void drawSmartBuilding(int idx) {
SmartBuilding& b = buildings[idx];
bool isSelected = (idx == selectedBuilding);
glPushMatrix();
glTranslatef(b.x, 0.0f, b.z);
if (isSelected) {
glDisable(GL_LIGHTING);
glColor3f(0.15f, 0.95f, 0.85f);
glLineWidth(3.0f);
glBegin(GL_LINE_LOOP);
glVertex3f(-3.6f, 0.03f, -2.0f);
glVertex3f( 3.6f, 0.03f, -2.0f);
glVertex3f( 3.6f, 0.03f,  2.4f);
glVertex3f(-3.6f, 0.03f,  2.4f);
glEnd();
glEnable(GL_LIGHTING);
}
for (int f = 0; f < NUM_FLOORS; f++) {
float y = (float)f;
// Architectural bands and two furnished rooms per floor.
bool cutaway=showInteriors && (isSelected || camDistance<22 || selectedBuilding<0);
float dx=viewX-b.x,dz=viewZ-b.z,dy=viewY-(y+.5f);
float dist2=dx*dx+dz*dz+dy*dy;
float detailRadius=graphicsQuality==2?32.f:graphicsQuality==1?17.f:9.f;
bool detailed=(inspectFloor==f+1 && isSelected)||(dist2<detailRadius*detailRadius && (!inspectFloor||inspectFloor==f+1));
for(int side=-1;side<=1;side+=2){
 box3(side*3.26f,y+.48f,1.70f,.15f,.96f,.17f,.85f,.76f,.62f);
 box3(side*2.02f,y+.07f,1.78f,2.55f,.13f,.16f,.78f,.68f,.55f);
 if(cutaway){if(detailed)classroom(y,side,f+1,idx==2);else{box3(side*2,y+.52f,-1.25f,1.55f,.40f,.06f,.19f,.31f,.26f);for(int j=0;j<2;j++)box3(side*2+(j-.5f)*.8f,y+.25f,-.25f,.52f,.12f,.42f,.53f,.36f,.21f);}box3(side*2.00f,y+.20f,1.72f,2.45f,.035f,.045f,.55f,.60f,.61f);}
 else{box3(side*2.02f,y+.50f,1.76f,2.35f,.63f,.045f,.36f,.58f,.68f);for(int j=0;j<3;j++)box3(side*(1.22f+j*.8f),y+.50f,1.8f,.05f,.65f,.05f,.86f,.78f,.65f);}
}

glColor3f(0.42f, 0.45f, 0.50f);
glPushMatrix();
glTranslatef(-2.0f, y - 0.02f, 0.2f);
glScalef(2.6f, 0.05f, 3.2f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(2.0f, y - 0.02f, 0.2f);
glScalef(2.6f, 0.05f, 3.2f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.0f, y - 0.02f, 1.25f);
glScalef(1.4f, 0.05f, 1.1f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.0f, y + 0.5f, -1.35f);
glScalef(6.6f, 1.0f, 0.1f);
glColor3f(0.26f, 0.30f, 0.38f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.85f, y + 0.45f, 0.72f);
glScalef(0.10f, 0.20f, 0.06f);
glColor3f(0.15f, 0.15f, 0.18f);
glutSolidCube(1.0f);
glPopMatrix();
glDisable(GL_LIGHTING);
glColor3f(b.callButtonLit[f] ? 1.0f : 0.3f, b.callButtonLit[f] ? 0.85f : 0.35f, b.callButtonLit[f] ? 0.1f : 0.4f);
glPushMatrix();
glTranslatef(0.85f, y + 0.45f, 0.76f);
glScalef(0.06f, 0.06f, 0.06f);
glutSolidCube(1.0f);
glPopMatrix();
if (isSelected && camDistance < 20.0f) {
glColor3f(0.2f, 0.95f, 0.85f);
drawText3D(-1.55f, y + 0.65f, -1.25f, "F" + to_string(f + 1));
}
glEnable(GL_LIGHTING);
}
glPushMatrix();
glTranslatef(0.0f, (float)NUM_FLOORS + 0.05f, 0.2f);
glScalef(6.8f, 0.14f, 3.4f);
glColor3f(0.24f, 0.27f, 0.32f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.0f, (float)NUM_FLOORS + 0.42f, 0.0f);
glScalef(1.8f, 0.65f, 1.8f);
glColor3f(b.r, b.g, b.b);
glutSolidCube(1.0f);
glPopMatrix();
glDisable(GL_LIGHTING);
if (b.emergencyActive || b.isOverloaded) {
glColor3f((alarmTick % 20 < 10) ? 1.0f : 0.2f, 0.05f, 0.05f);
} else {
glColor3f(0.1f, 0.85f, 0.35f);
}
glPushMatrix();
glTranslatef(0.0f, (float)NUM_FLOORS + 0.86f, 0.0f);
glScalef(0.26f, 0.26f, 0.26f);
glutSolidCube(1.0f);
glPopMatrix();
glColor3f(1.0f, 1.0f, 1.0f);
drawText3D(-1.8f, (float)NUM_FLOORS + 0.95f, 0.5f, camDistance>85 ? (idx==0?"ENG.":idx==1?"ACAD.":"LIBRARY") : camDistance>40 ? (idx==0?"ENGINEERING":idx==1?"ACADEMIC":"LIBRARY") : b.name);
glColor3f(0.35f, 0.85f, 1.0f);
glBegin(GL_LINES);
glVertex3f(-0.68f, 0.0f, -0.68f); glVertex3f(-0.68f, (float)NUM_FLOORS, -0.68f);
glVertex3f( 0.68f, 0.0f, -0.68f); glVertex3f( 0.68f, (float)NUM_FLOORS, -0.68f);
glVertex3f( 0.68f, 0.0f,  0.68f); glVertex3f( 0.68f, (float)NUM_FLOORS,  0.68f);
glVertex3f(-0.68f, 0.0f,  0.68f); glVertex3f(-0.68f, (float)NUM_FLOORS,  0.68f);
glEnd();
glEnable(GL_LIGHTING);
// Moving Elevator Cabin
glPushMatrix();
glTranslatef(0.0f, b.currentY, 0.0f);
glPushMatrix();
glTranslatef(0.0f, 0.03f, 0.0f);
glScalef(1.30f, 0.06f, 1.30f);
glColor3f(0.24f, 0.26f, 0.32f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.0f, 0.90f, 0.0f);
glScalef(1.30f, 0.06f, 1.30f);
if (b.emergencyActive || b.isOverloaded) glColor3f(0.95f, 0.15f, 0.15f);
else glColor3f(b.r, b.g, b.b);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.0f, 0.46f, -0.62f);
glScalef(1.30f, 0.86f, 0.05f);
glColor3f(0.20f, 0.35f, 0.58f);
glutSolidCube(1.0f);
glPopMatrix();
// Stainless steel cabin frame, handrails, floor indicator and red overload lamp.
for(int side=-1;side<=1;side+=2){
 box3(side*.64f,.46f,.60f,.045f,.86f,.06f,.64f,.69f,.72f);
 box3(side*.62f,.40f,0,.055f,.045f,1.1f,.74f,.77f,.78f);
}
box3(0,.91f,.64f,1.25f,.10f,.08f,.16f,.20f,.23f);
box3(0,.91f,.69f,.50f,.08f,.015f,.045f,.07f,.08f);
glDisable(GL_LIGHTING);
if(b.isOverloaded)glColor3f(1,.17f,.10f);else glColor3f(.28f,.95f,.58f);
if(camDistance<35)drawText3D(-.21f,.885f,.704f,b.isOverloaded?"OVERLOAD":"F"+to_string(b.currentFloor));
glEnable(GL_LIGHTING);
// Sliding Front Doors (Clearly visible cyan-silver panels)
glDisable(GL_LIGHTING);
glEnable(GL_BLEND);
glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
glDepthMask(GL_FALSE);
glColor4f(0.15f, 0.88f, 0.98f, 0.68f);
glPushMatrix();
glTranslatef(-0.31f - b.doorOpenAmount, 0.46f, 0.62f);
glScalef(0.60f, 0.84f, 0.05f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(0.31f + b.doorOpenAmount, 0.46f, 0.62f);
glScalef(0.60f, 0.84f, 0.05f);
glutSolidCube(1.0f);
glPopMatrix();
glPopMatrix(); // return from moving cabin to stationary building
float glassAlpha = isSelected ? 0.08f : 0.20f;
glColor4f(b.r * 0.6f + 0.3f, b.g * 0.6f + 0.35f, b.b * 0.6f + 0.4f, glassAlpha);
glPushMatrix();
glTranslatef(-3.3f, NUM_FLOORS * 0.5f, 0.2f);
glScalef(0.04f, (float)NUM_FLOORS, 3.2f);
glutSolidCube(1.0f);
glPopMatrix();
glPushMatrix();
glTranslatef(3.3f, NUM_FLOORS * 0.5f, 0.2f);
glScalef(0.04f, (float)NUM_FLOORS, 3.2f);
glutSolidCube(1.0f);
glPopMatrix();
if (!showInteriors) {
glPushMatrix();
glTranslatef(0.0f, NUM_FLOORS * 0.5f + 0.5f, 1.8f);
glScalef(1.38f, (float)(NUM_FLOORS - 1), 0.04f);
glutSolidCube(1.0f);
glPopMatrix();
}
glDepthMask(GL_TRUE);
glDisable(GL_BLEND);
glEnable(GL_LIGHTING);
glPopMatrix();
}
// --- DRAW CLICKABLE 2D BUTTON HELPER ---
void drawUIButton(float x, float y, float w, float h, const string& label, bool active) {
if (active) glColor3f(0.15f, 0.85f, 0.72f);
else glColor3f(0.18f, 0.24f, 0.34f);
glBegin(GL_QUADS);
glVertex2f(x, y);
glVertex2f(x + w, y);
glVertex2f(x + w, y + h);
glVertex2f(x, y + h);
glEnd();
glColor3f(0.45f, 0.75f, 0.95f);
glBegin(GL_LINE_LOOP);
glVertex2f(x, y);
glVertex2f(x + w, y);
glVertex2f(x + w, y + h);
glVertex2f(x, y + h);
glEnd();
glColor3f(active ? 0.05f : 0.95f, active ? 0.08f : 0.96f, active ? 0.12f : 1.0f);
drawText2D(x + 12, y + h * 0.35f, label, GLUT_BITMAP_HELVETICA_12);
}
// --- 2D HUD & CLICKABLE ELEVATOR CONTROL PANEL ---
void drawHUD() {
glDisable(GL_LIGHTING);
glDisable(GL_DEPTH_TEST);
glMatrixMode(GL_PROJECTION);
glPushMatrix();
glLoadIdentity();
gluOrtho2D(0, 1200, 0, 700);
glMatrixMode(GL_MODELVIEW);
glPushMatrix();
glLoadIdentity();
glColor3f(.045f,.10f,.16f);
glBegin(GL_QUADS);glVertex2f(0,630);glVertex2f(1200,630);glVertex2f(1200,700);glVertex2f(0,700);glEnd();
glBegin(GL_QUADS);glVertex2f(0,0);glVertex2f(1200,0);glVertex2f(1200,42);glVertex2f(0,42);glEnd();
glColor3f(0.15f, 0.95f, 0.85f);
drawText2D(20, 675, "SMART ELEVATOR CONTROL SYSTEM | 3D SIMULATION", GLUT_BITMAP_HELVETICA_18);
char perf[100];snprintf(perf,sizeof(perf),"%s | %.0f FPS | K: GRAPHICS",qualityName(),measuredFPS);drawText2D(900,675,perf);
int waiting=0,riding=0;for(const Person& p:people){waiting+=p.state==1;riding+=p.state==3;}
drawText2D(20,660,"ELEVATORS: "+to_string(NUM_BUILDINGS)+"  |  Floors: "+to_string(NUM_FLOORS)+" each  |  In cabins: "+to_string(riding)+"  |  Waiting: "+to_string(waiting)+"  |  Overloads: "+to_string(overloadEvents));
int activeIdx = (selectedBuilding >= 0) ? selectedBuilding : 0;
SmartBuilding& b = buildings[activeIdx];
int insideCount = 0;
for (size_t i = 0; i < people.size(); i++) {
if (people[i].buildingIdx == activeIdx && people[i].state == 3) insideCount++;
}
const char* doorStatus = (b.doorOpenAmount > 0.20f) ? "OPEN" : ((b.doorOpenAmount > 0.01f) ? "MOVING" : "CLOSED");
const char* modeStatus = b.manualDoorMode ? "MANUAL DOORS" : "AUTO DOORS";
char buf[256];
sprintf(buf, "BUILDING: %s  |  FLOOR: %d/7 (Target: %d)  |  DOORS: %s [%s]  |  LOAD: %d/%d",
b.name.c_str(), b.currentFloor, b.targetFloor, doorStatus, modeStatus, insideCount, MAX_CAPACITY);
glColor3f(0.95f, 0.96f, 1.0f);
drawText2D(20, 646, string(buf), GLUT_BITMAP_HELVETICA_12);
if(inspectFloor)drawText2D(850,646,"CLASSROOM FLOOR "+to_string(inspectFloor));
if (b.emergencyActive) {
if (alarmTick % 20 < 12) {
glColor3f(1.0f, 0.15f, 0.15f);
drawText2D(20, 616, "[!] EMERGENCY ALARM ACTIVE IN " + b.name + " - PRESS 'E' TO RESET", GLUT_BITMAP_HELVETICA_18);
}
} else if (b.isOverloaded) {
if (alarmTick % 20 < 12) {
glColor3f(1.0f, 0.55f, 0.10f);
drawText2D(20, 616, "[!] OVERLOAD WARNING (MAX 6 PEOPLE) - LIFT LOCKED - PRESS 'R' TO UNLOAD", GLUT_BITMAP_HELVETICA_18);
}
}
// --- RIGHT-SIDE CLICKABLE ELEVATOR CONTROL PANEL ---
glColor4f(0.08f, 0.11f, 0.18f, 0.88f);
glBegin(GL_QUADS);
glVertex2f(1030, 42);
glVertex2f(1200, 42);
glVertex2f(1200, 630);
glVertex2f(1030, 630);
glEnd();
glColor3f(0.15f, 0.95f, 0.85f);
drawText2D(1045, 612, "LIFT PANEL", GLUT_BITMAP_HELVETICA_12);
glColor3f(b.isOverloaded?1.f:.75f,b.isOverloaded?.30f:.90f,b.isOverloaded?.20f:.86f);
drawText2D(1045, 598, "LOAD: "+to_string(insideCount)+" / 6"+(b.isOverloaded?" OVER":""));
glColor3f(.15f,.95f,.85f);
drawText2D(1045, 580, string("F")+to_string(b.currentFloor)+(b.isMoving?(b.targetY>b.currentY?"  UP":"  DOWN"):"  STOPPED"));
// Clickable Floor Buttons 7 down to 1
for (int f = 7; f >= 1; f--) {
float btnY = 340 + (f - 1) * 35;
drawUIButton(1045, btnY, 125, 28, "FLOOR " + to_string(f), !b.isOverloaded && b.targetFloor == f);
}
// Clickable Door & Mode Buttons
drawUIButton(1045, 295, 125, 30, "OPEN DOORS (O)", b.doorOpenAmount > 0.20f);
drawUIButton(1045, 258, 125, 30, "CLOSE DOORS (X)", b.doorOpenAmount <= 0.01f && !b.doorsOpening);
drawUIButton(1045, 221, 125, 30, b.manualDoorMode ? "MODE: MANUAL" : "MODE: AUTO", b.manualDoorMode);
drawUIButton(1045, 184, 125, 30, b.emergencyActive ? "ALARM: ON (E)" : "ALARM: OFF (E)", b.emergencyActive);
drawUIButton(1045, 147, 125, 30, "CAMPUS MAP (G)", selectedBuilding < 0);
drawUIButton(1045,108,125,30,soundReady?(soundEnabled?"SOUND ON (N)":"SOUND OFF (N)"):"NO AUDIO DEVICE",soundReady && soundEnabled);
drawUIButton(1045,71,125,30,showInteriors?"CUTAWAY (I)":"EXTERIOR (I)",showInteriors);
for(int j=0;j<3;j++)drawUIButton(1045+j*43,45,39,21,to_string(j+1),selectedBuilding==j);
drawText2D(20, 25, "G: whole map | U: campus | T: town | F: follow bus | H/J: classrooms | I: cutaway | N: sound | V: cabin | B: horn");
 glColor3f(0.78f, 0.88f, 0.98f);
drawText2D(20, 8, "1-7: floor | O/X: doors | M: mode | Tab: building | W/S: zoom | P/R: load | E: alarm | G: campus | wheel: zoom | drag: rotate | K: graphics");
glPopMatrix();
glMatrixMode(GL_PROJECTION);
glPopMatrix();
glMatrixMode(GL_MODELVIEW);
glEnable(GL_DEPTH_TEST);
glEnable(GL_LIGHTING);
}
// --- MAIN RENDER ---
void display() {
int now=glutGet(GLUT_ELAPSED_TIME);if(!fpsClock)fpsClock=now;
++renderedFrames;if(now-fpsClock>=1000){measuredFPS=renderedFrames*1000.f/(now-fpsClock);renderedFrames=0;fpsClock=now;}
glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
int vw=std::max(1,winWidth*1030/1200),vh=std::max(1,winHeight*588/700);
glViewport(0,winHeight*42/700,vw,vh);
glMatrixMode(GL_PROJECTION);glLoadIdentity();gluPerspective((cameraMode==1 || inspectFloor || followCabinCam)?detailFov:45.0,(double)vw/vh,.1,400.0);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
if(cameraMode==1 && !buses.empty()){
 const Bus& b=buses[0];float a=b.heading*.01745329252f;viewX=b.x-8*cosf(a);viewY=5.8f;viewZ=b.z+8*sinf(a)+7;gluLookAt(b.x-8*cosf(a),5.8f,b.z+8*sinf(a)+7,b.x+2*cosf(a),.8f,b.z-2*sinf(a),0,1,0);
} else if (inspectFloor && selectedBuilding>=0) {
SmartBuilding& b=buildings[selectedBuilding];float y=inspectFloor-1.f;viewX=b.x+1.7f;viewY=y+.65f;viewZ=b.z+3.7f;
gluLookAt(b.x+1.7f,y+.65f,b.z+3.7f,b.x+1.9f,y+.42f,b.z-.4f,0,1,0);
} else if (followCabinCam && selectedBuilding >= 0) {
SmartBuilding& b = buildings[selectedBuilding];
viewX=b.x;viewY=b.currentY+.55f;viewZ=b.z-.40f;
gluLookAt(b.x, b.currentY + 0.55f, b.z - 0.40f,
b.x, b.currentY + 0.45f, b.z + 5.0f,
0.0f, 1.0f, 0.0f);
} else {
float radX = camAngleX * 3.14159f / 180.0f;
float radY = camAngleY * 3.14159f / 180.0f;
float camX = camTargetX + camDistance * cosf(radY) * sinf(radX);
float camY = camTargetY + camDistance * sinf(radY);
float camZ = camTargetZ + camDistance * cosf(radY) * cosf(radX);
if (camY < 0.4f) camY = 0.4f;
viewX=camX;viewY=camY;viewZ=camZ;
gluLookAt(camX, camY, camZ,
camTargetX, camTargetY, camTargetZ,
0.0f, 1.0f, 0.0f);
}
GLfloat sun[]={16,28,20,1}; glLightfv(GL_LIGHT0,GL_POSITION,sun);
drawTownEnvironment();
for (int i = 0; i < NUM_BUILDINGS; i++) {
drawSmartBuilding(i);
}
for (size_t i = 0; i < people.size(); i++) {
if(people[i].state!=10)drawPerson(people[i]);
}
for (size_t i = 0; i < cars.size(); i++) {
drawCar(cars[i]);
}
glViewport(0,0,winWidth,winHeight);
drawHUD();
glutSwapBuffers();
}
// Student movement and transport finite-state machine.
bool walkTo(Person& p,float x,float z,float speed=.075f){
 p.targetX=x;p.targetZ=z;float dx=x-p.x,dz=z-p.z,dist=sqrtf(dx*dx+dz*dz);p.walkPhase+=.28f;
 if(dist<=speed){p.x=x;p.z=z;return true;}p.x+=speed*dx/dist;p.z+=speed*dz/dist;return false;
}
void busDoor(const Bus& b,float& x,float& z){float a=b.heading*.01745329252f;x=b.x+cosf(a)*1.05f+sinf(a)*.52f;z=b.z-sinf(a)*1.05f+cosf(a)*.52f;}
void updateTransport(){
 // Wait for every boarding/alighting animation before moving. Buses never teleport.
 for(size_t i=0;i<buses.size();i++){
  Bus& b=buses[i];if(b.wait>0){b.wait--;if(b.wait==0){bool crossing=false;for(const Person& p:people)if(p.busId==(int)i&&(p.state==9||p.state==11))crossing=true;if(crossing)b.wait=15;else{playEffect(DOOR_CLOSE);b.stop=-1;}}continue;}
  float step=b.speed;
  // Yield to students already on the zebra crossing, before entering it.
  if(fabs(b.z+.6f)<.4f&&b.x>=-5.0f&&b.x<=-1.65f){
   for(const Person& p:people)if((p.state==12||p.state==13)&&p.classTimer==1&&fabs(p.x)<1.0f&&p.z>-2.15f&&p.z<1.05f)step=0;
  }
  for(size_t j=0;j<buses.size();j++)if(i!=j){float gap=forwardGap(b.distance,buses[j].distance);if(gap<4.3f)step=0;}
  int next=-1;float best=routeLength;for(int k=0;k<2;k++){float gap=forwardGap(b.distance,stopDistance[k]);if(gap>.001f&&gap<best){best=gap;next=k;}}
  if(next>=0&&best<=step){b.distance=stopDistance[next];b.stop=next;b.wait=260;playEffect(DOOR_OPEN);}else{b.distance+=step;if(b.distance>=routeLength)b.distance-=routeLength;}
  locateBus(b);
 }
 for(size_t i=0;i<people.size();i++){
  Person& p=people[i];if(p.state<7)continue;
  if(p.state==7){if(walkTo(p,p.targetX,p.targetZ))p.state=8;}
  else if(p.state==8){int stop=p.toCampus?1:0;
   for(size_t j=0;j<buses.size();j++)if(buses[j].stop==stop&&buses[j].wait>50&&busLoad(j)<BUS_CAPACITY){p.busId=j;p.state=9;break;}
  }else if(p.state==9){Bus& b=buses[p.busId];float x,z;busDoor(b,x,z);if(walkTo(p,x,z,.085f)){p.state=10;p.x=b.x;p.z=b.z;}}
  else if(p.state==10){Bus& b=buses[p.busId];p.x=b.x;p.z=b.z;int destination=p.toCampus?0:1;if(b.stop==destination&&b.wait>25){float x,z;busDoor(b,x,z);p.x=x;p.z=z;p.state=11;}}
  else if(p.state==11){int stop=p.toCampus?0:1;float x=STOP_X[stop]+((int)(i%5)-2)*.26f,z=STOP_Z[stop];if(walkTo(p,x,z,.08f)){p.busId=-1;p.classTimer=0;if(p.toCampus){p.state=12;delivered++;}else{p.state=14;p.classTimer=200+(i%7)*35;returned++;}}}
  else if(p.state==12){ // Campus stop -> sidewalk -> zebra crossing -> academic entrance.
   SmartBuilding& b=buildings[p.buildingIdx];
   if(p.classTimer==0){if(walkTo(p,0,1.7f))p.classTimer=1;}
   else if(p.classTimer==1){bool traffic=false;for(const Bus& bus:buses)if(fabs(bus.z+.6f)<1.5f&&bus.x>-5&&bus.x<1.8f)traffic=true;if(traffic&&p.z>1.1f)continue;if(walkTo(p,0,-2.65f))p.classTimer=2;}
   else if(p.classTimer==2){if(walkTo(p,b.x,-2.65f))p.classTimer=3;}
   else{p.startFloor=1;p.destFloor=2+rand()%(NUM_FLOORS-1);p.targetX=b.x;p.targetZ=b.z+1.1f;p.classTimer=0;p.state=0;p.toCampus=false;}
  }else if(p.state==13){ // Academic entrance -> crossing -> campus stop (return journey).
   if(p.classTimer==0){if(walkTo(p,0,-2.65f))p.classTimer=1;}
   else if(p.classTimer==1){bool traffic=false;for(const Bus& bus:buses)if(fabs(bus.z+.6f)<1.5f&&bus.x>-5&&bus.x<1.8f)traffic=true;if(traffic&&p.z< -2.2f)continue;if(walkTo(p,0,1.7f))p.classTimer=2;}
   else{p.toCampus=false;p.state=7;queueTarget(p,i);}
  }else if(p.state==14){ // Walk back toward the residential lane, then commute again.
   float x=34.f+(i%9)*2.7f,z=21.9f+(i%3)*.45f;
   if(walkTo(p,x,z)&&--p.classTimer<=0){p.toCampus=true;p.state=7;queueTarget(p,i);}
  }
 }
}

// Extra passenger steps out to a waiting position, not through a wall.
void unloadPassenger(int idx){
 SmartBuilding& b=buildings[idx];
 if(b.isMoving || fabs(b.currentY-roundf(b.currentY))>.02f || b.doorOpenAmount<.24f)return;
 for(int i=(int)people.size()-1;i>=0;i--){Person& p=people[i];if(p.buildingIdx==idx && p.state==3){
  p.startFloor=b.currentFloor;p.state=15;p.targetX=b.x;p.targetZ=b.z+1.25f;p.classTimer=0;
  if(p.destFloor==p.startFloor)p.destFloor=p.startFloor==1?2:1;
  b.doorsOpening=true;b.doorWaitTimer=90;boardingLocked[idx]=true;return;
 }}
}
// --- SIMULATION UPDATE ---
void simulateTick() {
alarmTick++;
for(Car& c:highwayCars){c.x+=c.speedX;if(c.x>108)c.x=-88;if(c.x< -88)c.x=108;}
updateTransport();
// Smooth camera glide.
camTargetX += (desiredTargetX - camTargetX) * .14f;
camTargetY += (desiredTargetY - camTargetY) * .14f;
camTargetZ += (desiredTargetZ - camTargetZ) * .14f;
camDistance += (desiredDistance - camDistance) * .14f;
camAngleY += (desiredAngleY - camAngleY) * .14f;

for (int bIdx = 0; bIdx < NUM_BUILDINGS; bIdx++) {
SmartBuilding& b = buildings[bIdx];
int insideCount = 0; bool crossing=false;
for (size_t i = 0; i < people.size(); i++) {
if(people[i].buildingIdx!=bIdx)continue;
if(people[i].state==3)insideCount++;
if(people[i].state==2 || ((people[i].state==4 || people[i].state==15) && people[i].classTimer==0))crossing=true;
}
bool wasOverloaded=b.isOverloaded;
b.isOverloaded = (insideCount > MAX_CAPACITY);
if(b.isOverloaded){if(!wasOverloaded){overloadEvents++;overloadTicks[bIdx]=0;}boardingLocked[bIdx]=true;overloadTicks[bIdx]++;}
else{overloadTicks[bIdx]=0;if(wasOverloaded){b.doorsOpening=true;b.doorWaitTimer=90;}}
if(b.isOverloaded && !b.emergencyActive && overloadTicks[bIdx]>=160 && b.doorOpenAmount>=.24f){unloadPassenger(bIdx);insideCount--;crossing=true;}

bool wasMoving=b.isMoving; float oldDoor=b.doorOpenAmount;
if (b.emergencyActive || b.isOverloaded) {
b.isMoving = false;
b.doorsOpening = fabs(b.currentY-roundf(b.currentY))<.02f;
b.holdDoorsOpen=false;
} else {
if (b.manualOverrideTimer > 0) {
b.manualOverrideTimer--;
} else if (!b.isMoving && !b.doorsOpening && b.doorOpenAmount <= 0.01f && !b.holdDoorsOpen) {
if (insideCount > 0) {
for (size_t i = 0; i < people.size(); i++) {
if (people[i].buildingIdx == bIdx && people[i].state == 3) {
b.targetFloor = people[i].destFloor;
b.targetY = (float)(b.targetFloor - 1);
break;
}
}
} else {
for (size_t i = 0; i < people.size(); i++) {
if (people[i].buildingIdx == bIdx && people[i].state == 1) {
b.targetFloor = people[i].startFloor;
b.targetY = (float)(b.targetFloor - 1);
break;
}
}
}
}
float diff = b.targetY - b.currentY;
if(crossing){b.isMoving=false;b.doorsOpening=true;b.doorWaitTimer=90;}
else if (fabs(diff) > 0.02f) {
if (b.doorOpenAmount > 0.01f) {
b.doorsOpening = false;
b.holdDoorsOpen = false;
} else {
b.isMoving = true;
boardingLocked[bIdx]=false;
b.currentY += (fabs(diff)<.036f ? diff : (diff > 0.0f ? .036f : -.036f));
b.currentFloor = (int)roundf(b.currentY) + 1;
}
} else {
b.currentY = b.targetY;
b.currentFloor = b.targetFloor;
bool waitingHere=false;
for(size_t k=0;k<people.size();k++) if(people[k].buildingIdx==bIdx && people[k].state==1 && people[k].startFloor==b.currentFloor && insideCount<MAX_CAPACITY && !boardingLocked[bIdx]) waitingHere=true;
if (b.isMoving || (waitingHere && !b.doorsOpening && b.doorOpenAmount<=.01f && b.manualOverrideTimer==0)) {
if(wasMoving)playEffect(DING);
b.isMoving = false;
b.callButtonLit[b.currentFloor - 1] = false;
if (!b.manualDoorMode) {
b.doorsOpening = true;
b.doorWaitTimer = 90;
}
}
}
}
// Smooth Door Slide Animation
if (b.doorsOpening || b.holdDoorsOpen) {
if (b.doorOpenAmount < 0.30f) {
b.doorOpenAmount = std::min(.30f,b.doorOpenAmount+.025f);
} else if (!b.emergencyActive && !b.isOverloaded && !b.holdDoorsOpen && !b.manualDoorMode) {
if (b.doorWaitTimer > 0) b.doorWaitTimer--;
else b.doorsOpening = false;
}
} else if (b.doorOpenAmount > 0.0f) {
b.doorOpenAmount -= 0.025f;
if (b.doorOpenAmount < 0.0f) b.doorOpenAmount = 0.0f;
}
if(oldDoor<=.001f && b.doorOpenAmount>.001f)playEffect(DOOR_OPEN);
if(oldDoor>=.299f && b.doorOpenAmount<.299f)playEffect(DOOR_CLOSE);
}
// Update Townspeople AI
const float cabinOffX[CABIN_SLOTS] = { -.40f, 0, .40f, -.40f, 0, .40f, 0 };
const float cabinOffZ[CABIN_SLOTS] = { -.34f,-.34f,-.34f,.08f,.08f,.08f,.43f };
int slotCounters[NUM_BUILDINGS] = { 0 };
for (size_t i = 0; i < people.size(); i++) {
Person& p = people[i];
if(p.state>=7 && p.state!=15)continue;
SmartBuilding& b = buildings[p.buildingIdx];
if (p.state == 0) {
p.walkPhase += 0.22f;
float dx = p.targetX - p.x;
float dz = p.targetZ - p.z;
float dist = sqrtf(dx * dx + dz * dz);
if (dist > 0.15f) {
p.x += (dx / dist) * 0.045f;
p.z += (dz / dist) * 0.045f;
} else {
p.state = 1;
p.armRaise = 1.0f;
b.callButtonLit[p.startFloor - 1] = true;
}
} else if (p.state == 1) {
if (p.armRaise > 0.0f) p.armRaise -= 0.03f;
b.callButtonLit[p.startFloor - 1] = true;
int reserved=0; for(size_t k=0;k<people.size();k++) if(people[k].buildingIdx==p.buildingIdx && (people[k].state==2 || people[k].state==3)) reserved++;
if (!b.isMoving && b.currentFloor == p.startFloor && b.doorOpenAmount >= 0.24f && !b.emergencyActive && !b.isOverloaded && !boardingLocked[p.buildingIdx] && reserved<CABIN_SLOTS) {
p.state = 2;
b.doorWaitTimer=90;
p.targetX = b.x;
p.targetZ = b.z;
}
} else if (p.state == 2) {
b.doorWaitTimer=90;
p.walkPhase += 0.22f;
if(walkTo(p,b.x,b.z+.10f,.04f))p.state=3;
} else if (p.state == 3) {
int s = slotCounters[p.buildingIdx] % CABIN_SLOTS;
slotCounters[p.buildingIdx]++;
p.x = b.x + cabinOffX[s];
p.z = b.z + cabinOffZ[s];
p.y = b.currentY;
if (!b.isMoving && b.currentFloor == p.destFloor && b.doorOpenAmount >= 0.24f) {
p.state = 4;
p.targetX=b.x; p.targetZ=b.z+1.25f; p.classTimer=0;
}
} else if(p.state==15){
 if(p.classTimer==0){if(walkTo(p,b.x,b.z+1.25f,.04f)){p.classTimer=1;p.targetX=b.x+.52f;p.targetZ=b.z+1.25f;}}
 else if(p.classTimer==1){if(walkTo(p,b.x+.52f,b.z+1.25f,.04f))p.classTimer=2;}
 else if(!boardingLocked[p.buildingIdx] && (b.isMoving || b.currentFloor!=p.startFloor)){p.state=0;p.targetX=b.x;p.targetZ=b.z+1.1f;}
} else if (p.state == 4) {
p.walkPhase += 0.22f;
// Exit through the lift doorway first, then visit a classroom via the front corridor.
float dx=p.targetX-p.x,dz=p.targetZ-p.z,dist=sqrtf(dx*dx+dz*dz);
if(dist>.055f){float step=std::min(.04f,dist);p.x+=dx/dist*step;p.z+=dz/dist*step;}
else if(p.classTimer==0){p.classTimer=1;if(p.y>.01f){p.targetX=b.x+((i%2)?2.1f:-2.1f);p.targetZ=b.z+1.25f;}else{p.targetX=b.x;p.targetZ=-2.65f;}}
else if(p.y>.01f && p.classTimer==1){p.classTimer=2;p.targetZ=b.z+.77f;}
else if(p.y>.01f){p.state=5;p.classTimer=180+(int)(i%5)*40;}
else{p.toCampus=false;p.busId=-1;p.state=13;p.classTimer=0;}
} else if(p.state==6){p.walkPhase+=.22f;p.z+=.04f;if(p.z>=b.z+1.25f){p.targetX=b.x;p.targetZ=b.z+1.1f;p.state=0;}} else if(p.state==5){ // attend class, then request the ground floor
 if(p.classTimer>0)p.classTimer--;else{p.startFloor=(int)roundf(p.y)+1;p.destFloor=1;p.targetX=p.x;p.targetZ=b.z+1.25f;p.state=6;}
}
}
}
// Fixed 16 ms simulation steps preserve movement speed at lower FPS.
// Limit catch-up to 8 steps per callback to prevent runaway backlog.
void update(int value){
 static int last=glutGet(GLUT_ELAPSED_TIME), lastDraw=last, debt=16;
 int now=glutGet(GLUT_ELAPSED_TIME);
 debt+=std::max(0,std::min(128,now-last));last=now;
 int steps=0;while(debt>=16 && steps<8){simulateTick();debt-=16;++steps;}
 pumpAudio();
 int frameInterval=graphicsQuality==0?40:graphicsQuality==1?33:16;
 if(now-lastDraw>=frameInterval){glutPostRedisplay();lastDraw=now;}
 glutTimerFunc(8,update,0);
}
// --- MOUSE CONTROLS (HANDLES RIGHT-PANEL UI CLICKS + 3D BUILDINGS) ---
void zoomCamera(bool zoomIn){
 if(cameraMode==1 || inspectFloor || followCabinCam){detailFov=std::max(22.f,std::min(75.f,detailFov*(zoomIn?.88f:1.14f)));}
 else{desiredDistance=std::max(3.f,std::min(170.f,desiredDistance*(zoomIn?.88f:1.13636f)));}
 glutPostRedisplay();
}
void mouseButton(int button, int state, int x, int y) {
// FreeGLUT reports wheel up/down as mouse buttons 3 and 4.
if(button==3 || button==4){if(state==GLUT_DOWN)zoomCamera(button==3);return;}
if (button == GLUT_LEFT_BUTTON) {
if (state == GLUT_DOWN) {
isDragging = true;
lastMouseX = x;
lastMouseY = y;
clickStartX = x;
clickStartY = y;
} else {
isDragging = false;
if (abs(x - clickStartX) < 6 && abs(y - clickStartY) < 6) {
// Convert window coords to 1200x700 HUD coords
float uiX = (float)x * 1200.0f / (float)winWidth;
float uiY = 700.0f - ((float)y * 700.0f / (float)winHeight);
// Check if user clicked the Right-Side Lift Control Panel
if(uiY>=45 && uiY<=66){for(int j=0;j<3;j++)if(uiX>=1045+j*43 && uiX<=1084+j*43){flyToBuilding(j);return;}}
if (uiX >= 1045 && uiX <= 1170) {
for (int f = 1; f <= 7; f++) {
float btnY = 340 + (f - 1) * 35;
if (uiY >= btnY && uiY <= btnY + 28) {
commandFloor(f);
return;
}
}
if (uiY >= 295 && uiY <= 325) { commandOpenDoors(); return; }
if (uiY >= 258 && uiY <= 288) { commandCloseDoors(); return; }
if (uiY >= 221 && uiY <= 251) {
int idx = (selectedBuilding >= 0) ? selectedBuilding : 0;
buildings[idx].manualDoorMode = !buildings[idx].manualDoorMode;
if (!buildings[idx].manualDoorMode) buildings[idx].holdDoorsOpen = false;
return;
}
if (uiY >= 184 && uiY <= 214) {
int idx = (selectedBuilding >= 0) ? selectedBuilding : 0;
buildings[idx].emergencyActive = !buildings[idx].emergencyActive;
return;
}
if(uiY>=108 && uiY<=138){soundEnabled=!soundEnabled;return;}
if(uiY>=71 && uiY<=101){showInteriors=!showInteriors;return;}
if (uiY >= 147 && uiY <= 177) {
flyToBuilding(-1);
return;
}
}
// Otherwise select one of the 3 buildings in 3D town
if(uiX>=1030)return;
// Use Tab to select buildings reliably from any camera angle.
}
}
}
}
void mouseMove(int x, int y) {
if (isDragging) {
camAngleX += (x - lastMouseX) * 0.45f;
desiredAngleY += (y - lastMouseY) * 0.45f;
if (desiredAngleY > 78.0f) desiredAngleY = 78.0f;
if (desiredAngleY < 8.0f) desiredAngleY = 8.0f;
lastMouseX = x;
lastMouseY = y;
}
}
// --- KEYBOARD CONTROLS ---
void keyboard(unsigned char key, int x, int y) {
int idx = (selectedBuilding >= 0) ? selectedBuilding : 0;
if (key == '\t') {
flyToBuilding((selectedBuilding + 1) % NUM_BUILDINGS);
} else if(key=='t'||key=='T'){flyToBuilding(-1);desiredTargetX=46;desiredTargetZ=12;desiredDistance=45;desiredAngleY=51;
} else if(key=='u'||key=='U'){flyToBuilding(-1);desiredTargetX=0;desiredTargetZ=8;desiredDistance=59;desiredAngleY=50;
} else if(key=='f'||key=='F'){if(cameraMode==1)flyToBuilding(-1);else{cameraMode=1;inspectFloor=0;followCabinCam=false;detailFov=45.f;}
} else if(key=='k'||key=='K'){graphicsQuality=(graphicsQuality+1)%3;glutPostRedisplay();
} else if(key=='n'||key=='N'){soundEnabled=!soundEnabled;
} else if(key=='i'||key=='I'){showInteriors=!showInteriors;
} else if(key=='b'||key=='B'){playEffect(BUS_HORN);
} else if(key=='h'||key=='H'){cameraMode=0;if(inspectFloor){inspectFloor=0;}else{if(selectedBuilding<0)flyToBuilding(0);showInteriors=true;followCabinCam=false;inspectFloor=buildings[selectedBuilding].currentFloor;}
} else if(key=='j'||key=='J'){cameraMode=0;if(selectedBuilding<0)flyToBuilding(0);showInteriors=true;followCabinCam=false;inspectFloor=inspectFloor%NUM_FLOORS+1;
} else if (key == 'g' || key == 'G') {
flyToBuilding(-1);
} else if (key >= '1' && key <= '7') {
commandFloor(key - '0');
} else if (key == 'o' || key == 'O') {
commandOpenDoors();
} else if (key == 'x' || key == 'X' || key == 'c' || key == 'C') {
commandCloseDoors();
} else if (key == 'm' || key == 'M') {
buildings[idx].manualDoorMode = !buildings[idx].manualDoorMode;
if (!buildings[idx].manualDoorMode) buildings[idx].holdDoorsOpen = false;
} else if (key == 'w' || key == 'W' || key == '+' || key == '=') {
zoomCamera(true);
} else if (key == 's' || key == 'S' || key == '-') {
zoomCamera(false);
} else if (key == 'v' || key == 'V') {
if (selectedBuilding < 0) flyToBuilding(0);
cameraMode=0;inspectFloor=0;followCabinCam = !followCabinCam;
} else if (key == 'e' || key == 'E') {
buildings[idx].emergencyActive = !buildings[idx].emergencyActive;
 } else if (key == 'p' || key == 'P') {
SmartBuilding& b = buildings[idx];int count=0;for(const Person& p:people)if(p.buildingIdx==idx&&(p.state==2||p.state==3))count++;
if(!b.isMoving && fabs(b.currentY-roundf(b.currentY))<.02f && count<CABIN_SLOTS && !b.emergencyActive){
 b.doorsOpening=true;b.doorWaitTimer=180;int dest=b.currentFloor==7?1:7;
 people.push_back({b.x,b.currentY,b.z,b.x,b.z,idx,b.currentFloor,dest,3,.95f,.2f,.6f,0,0,0,-1,false});
 if(count+1>MAX_CAPACITY){b.isOverloaded=true;overloadTicks[idx]=0;boardingLocked[idx]=true;overloadEvents++;}
}
} else if (key == 'r' || key == 'R') {
if(buildings[idx].isOverloaded)unloadPassenger(idx);
} else if (key == 'q' || key == 'Q' || key == 27) {
exit(0);
}
}
void specialKeys(int key, int x, int y) {
float panSpeed = 0.8f;
if (key == GLUT_KEY_LEFT)  desiredTargetX -= panSpeed;
if (key == GLUT_KEY_RIGHT) desiredTargetX += panSpeed;
if (key == GLUT_KEY_UP)    desiredTargetZ -= panSpeed;
if (key == GLUT_KEY_DOWN)  desiredTargetZ += panSpeed;
}
void reshape(int w, int h) {
if (h == 0) h = 1;
winWidth = w;
winHeight = h;
glViewport(0, 0, w, h);
glMatrixMode(GL_PROJECTION);
glLoadIdentity();
gluPerspective(45.0, (double)w / (double)h, 0.1, 400.0);
glMatrixMode(GL_MODELVIEW);
}
int main(int argc, char** argv) {
glutInit(&argc, argv);
glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
glutInitWindowSize(1280, 760);
glutCreateWindow("Smart Elevator Control System - 3D Simulation (K: Graphics Quality)");
glEnable(GL_DEPTH_TEST);
setupLighting();
initTown();
initAudio();
glClearColor(0.45f, 0.72f, 0.95f, 1.0f);
glutDisplayFunc(display);
glutReshapeFunc(reshape);
glutKeyboardFunc(keyboard);
glutSpecialFunc(specialKeys);
glutMouseFunc(mouseButton);
glutMotionFunc(mouseMove);
glutTimerFunc(16, update, 0);
glutMainLoop();
return 0;
}
