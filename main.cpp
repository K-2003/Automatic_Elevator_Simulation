#include <windows.h>
#include <GL/glut.h>
#include <string>
#include <cmath>
#include <cstdlib>

using namespace std;

// Elevator Simulation States
float currentY = 2.0f;       // Floor 3 = 2.0f
float targetY = 2.0f;
int currentFloor = 3;
int targetFloor = 3;
int predictedBusyFloor = 4;

// Door & Movement States
float doorOpenAmount = 0.0f;
bool doorsOpening = false;
bool isMoving = false;
int doorWaitTimer = 0;

// 5-Trip Auto Cycle States
int demoTripsRemaining = 0;
bool goingUpCycle = true;

// Safety & Feature Toggles
bool isOverload = false;
bool isObstruction = false;
bool isEmergencyStop = false;
bool isAlarmActive = false;
bool isDiagnosticRunning = false;
int diagnosticTimer = 0;
bool predictionOn = true;

// Modes
int travelMode = 0; // 0 = NORMAL, 1 = ECO, 2 = EXPRESS
int cabinMode = 0;  // 0 = PASSENGER, 1 = VIP, 2 = CARGO

// Metrics
int tripsCompleted = 0;
int doorCycles = 0;
float motorTemp = 38.2f;
float energyRecovered = 0.0f;
int blinkCounter = 0;

// Camera Orbit Variables
float camAngleX = 25.0f;
float camAngleY = 20.0f;
float camDistance = 7.5f;
int lastMouseX = 0, lastMouseY = 0;
int clickStartX = 0, clickStartY = 0;
bool isDragging = false;

// --- 2D HUD HELPER FUNCTIONS ---
void drawText(float x, float y, const string& text, void* font = GLUT_BITMAP_HELVETICA_12) {
    glRasterPos2f(x, y);
    size_t len = text.length();
    for (size_t i = 0; i != len; i++) {
        glutBitmapCharacter(font, text.at(i));
    }
}

void drawPanelBox(float x, float y, float w, float h) {
    glColor3f(0.15f, 0.35f, 0.45f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
    glEnd();
}

void drawCircle(float cx, float cy, float r, bool filled) {
    glBegin(filled ? GL_POLYGON : GL_LINE_LOOP);
    int segments = 24;
    for (int i = 0; i != segments; i++) {
        float theta = 2.0f * 3.1415926f * float(i) / float(segments);
        glVertex2f(cx + r * cosf(theta), cy + r * sinf(theta));
    }
    glEnd();
}

// --- 3D LIGHTING SETUP ---
void setupLighting() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

    GLfloat lightPos[] = { 4.0f, 7.0f, 5.0f, 1.0f };
    GLfloat ambientLight[] = { 0.25f, 0.25f, 0.3f, 1.0f };
    GLfloat diffuseLight[] = { 0.9f, 0.9f, 0.95f, 1.0f };

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambientLight);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuseLight);
}

// --- 3D SCENE RENDERING ---
void drawShaft() {
    glDisable(GL_LIGHTING);
    glLineWidth(1.2f);

    for (int f = 0; f != 5; f++) {
        float y = (float)f;
        glColor3f(0.1f, 0.45f, 0.65f);
        glBegin(GL_LINE_LOOP);
            glVertex3f(-1.0f, y, -1.0f);
            glVertex3f( 1.0f, y, -1.0f);
            glVertex3f( 1.0f, y,  1.0f);
            glVertex3f(-1.0f, y,  1.0f);
        glEnd();

        string floorLabel = "FLOOR " + to_string(f + 1);
        glColor3f(0.0f, 0.8f, 0.6f);
        glRasterPos3f(-1.8f, y + 0.35f, 0.0f);
        size_t len = floorLabel.length();
        for (size_t i = 0; i != len; i++) {
            glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, floorLabel.at(i));
        }
    }

    // 4 Vertical Guide Rails
    glColor3f(0.2f, 0.6f, 0.8f);
    glBegin(GL_LINES);
        glVertex3f(-1.0f, 0.0f, -1.0f); glVertex3f(-1.0f, 4.6f, -1.0f);
        glVertex3f( 1.0f, 0.0f, -1.0f); glVertex3f( 1.0f, 4.6f, -1.0f);
        glVertex3f( 1.0f, 0.0f,  1.0f); glVertex3f( 1.0f, 4.6f,  1.0f);
        glVertex3f(-1.0f, 0.0f,  1.0f); glVertex3f(-1.0f, 4.6f,  1.0f);
    glEnd();

    // Overhead Steel Cable
    glColor3f(0.7f, 0.7f, 0.7f);
    glBegin(GL_LINES);
        glVertex3f(0.0f, currentY + 0.8f, 0.0f);
        glVertex3f(0.0f, 4.8f, 0.0f);
    glEnd();

    glEnable(GL_LIGHTING);
}

void drawCabin() {
    glPushMatrix();
    glTranslatef(0.0f, currentY + 0.4f, 0.0f);

    // Flashing Red Beacon on top of Cabin
    bool alertFlash = ((isAlarmActive || isOverload || isEmergencyStop) && ((blinkCounter % 20) != 0) && ((blinkCounter % 20) == (blinkCounter % 10)));
    glPushMatrix();
        glTranslatef(0.0f, 0.46f, 0.0f);
        if (alertFlash) glColor3f(1.0f, 0.0f, 0.0f);
        else glColor3f(0.2f, 0.2f, 0.2f);
        glutSolidSphere(0.08f, 16, 16);
    glPopMatrix();

    // Main Shaded 3D Cabin Body
    if (alertFlash) {
        glColor3f(0.95f, 0.15f, 0.15f);
    } else if (isDiagnosticRunning) {
        glColor3f(0.1f, 0.85f, 0.4f);
    } else if (cabinMode == 1) {
        glColor3f(0.85f, 0.65f, 0.1f);
    } else if (cabinMode == 2) {
        glColor3f(0.55f, 0.35f, 0.2f);
    } else {
        glColor3f(0.2f, 0.45f, 0.9f);
    }
    glutSolidCube(0.8f);

    // Sliding Front Doors
    glColor3f(0.0f, 0.85f, 0.85f);

    // Left Door
    glPushMatrix();
        glTranslatef(-0.2f - doorOpenAmount, 0.0f, 0.41f);
        glScalef(0.38f, 0.76f, 0.05f);
        glutSolidCube(1.0f);
    glPopMatrix();

    // Right Door
    glPushMatrix();
        glTranslatef(0.2f + doorOpenAmount, 0.0f, 0.41f);
        glScalef(0.38f, 0.76f, 0.05f);
        glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix();
}

// Helper to format 1 decimal place cleanly
string formatOneDecimal(float val) {
    int whole = (int)val;
    int frac = abs((int)((val - whole) * 10));
    return to_string(whole) + "." + to_string(frac);
}

// --- RIGHT-SIDE SMARTLIFT DASHBOARD ---
void drawDashboard() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, 1200, 0, 700);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // Title
    glColor3f(0.0f, 0.9f, 0.7f);
    drawText(140, 650, "SMARTLIFT 3D", GLUT_BITMAP_TIMES_ROMAN_24);

    // Status Banners
    if (isAlarmActive) {
        glColor3f(1.0f, 0.1f, 0.1f);
        drawText(80, 620, "!!! EMERGENCY ALARM ACTIVE (PRESS 'A' TO SILENCE) !!!", GLUT_BITMAP_HELVETICA_18);
    } else if (demoTripsRemaining != 0) {
        glColor3f(0.1f, 1.0f, 0.5f);
        drawText(110, 620, "AUTO 5-TRIP CYCLE ACTIVE: " + to_string(demoTripsRemaining) + " TRIPS LEFT", GLUT_BITMAP_HELVETICA_18);
    }

    // --- PANEL 1: SMART NAVIGATION ---
    drawPanelBox(650, 480, 500, 160);
    glColor3f(0.2f, 0.8f, 0.9f);
    drawText(670, 615, "SMART NAVIGATION", GLUT_BITMAP_HELVETICA_18);

    glColor3f(0.9f, 0.9f, 0.2f);
    drawText(670, 585, "PREDICTED BUSY FLOOR: " + to_string(predictedBusyFloor));

    glColor3f(0.2f, 1.0f, 0.4f);
    drawText(670, 560, "CURRENT FLOOR: " + to_string(currentFloor));

    glColor3f(0.9f, 0.9f, 0.9f);
    drawText(670, 535, "DESTINATION: " + to_string(targetFloor));

    for (int i = 1; i != 6; i++) {
        float cx = 710 + (i - 1) * 90;
        float cy = 505;
        if (i == currentFloor) glColor3f(0.1f, 1.0f, 0.3f);
        else if (i == targetFloor) glColor3f(1.0f, 0.8f, 0.1f);
        else glColor3f(0.3f, 0.6f, 0.9f);

        drawCircle(cx, cy, 9.0f, (i == currentFloor || i == targetFloor));
        drawText(cx - 3, cy - 22, to_string(i));
    }

    // --- PANEL 2: SMART CONTROL PANEL ---
    drawPanelBox(650, 260, 500, 200);
    glColor3f(0.2f, 0.8f, 0.9f);
    drawText(670, 435, "SMART CONTROL PANEL", GLUT_BITMAP_HELVETICA_18);

    glColor3f(0.85f, 0.85f, 0.85f);
    string tModeStr = (travelMode == 0) ? "NORMAL" : (travelMode == 1 ? "ECO SAVER" : "EXPRESS");
    drawText(670, 405, "TRAVEL MODE: " + tModeStr);

    string cModeStr = (cabinMode == 0) ? "PASSENGER" : (cabinMode == 1 ? "VIP EXPRESS" : "CARGO");
    drawText(670, 380, "CABIN MODE: " + cModeStr);

    drawText(670, 355, string("PREDICTION: ") + (predictionOn ? "ON" : "OFF"));
    drawText(670, 330, "ENERGY RECOVERED: " + formatOneDecimal(energyRecovered) + " UNITS");
    drawText(670, 305, "TRIPS COMPLETED: " + to_string(tripsCompleted));

    glColor3f(isOverload ? 1.0f : 0.2f, isOverload ? 0.2f : 1.0f, 0.2f);
    drawText(670, 280, string("OVERLOAD: ") + (isOverload ? "YES" : "NO") + "   |   ALARM: " + (isAlarmActive ? "ON" : "OFF"));

    // --- PANEL 3: DIGITAL TWIN DIAGNOSTICS ---
    drawPanelBox(650, 110, 500, 130);
    glColor3f(0.2f, 0.8f, 0.9f);
    drawText(670, 215, "DIGITAL TWIN DIAGNOSTICS", GLUT_BITMAP_HELVETICA_18);

    glColor3f(0.9f, 0.7f, 0.2f);
    drawText(670, 185, "MOTOR TEMPERATURE: " + formatOneDecimal(motorTemp) + " C");

    glColor3f(0.85f, 0.85f, 0.85f);
    drawText(670, 160, "DOOR CYCLES: " + to_string(doorCycles) + "   |   HEALTH: " + (isDiagnosticRunning ? "SCANNING..." : "OPTIMAL"));

    glColor3f(isObstruction ? 1.0f : 0.2f, isObstruction ? 0.2f : 1.0f, 0.2f);
    drawText(670, 135, string("OBSTRUCTION: ") + (isObstruction ? "DETECTED (DOOR BLOCKED)" : "CLEAR"));

    // --- BOTTOM STATUS & CONTROLS ---
    glColor3f(1.0f, 1.0f, 1.0f);
    string sysStatus = "SYSTEM IDLE - CLICK WINDOW FOR 5-TRIP CYCLE";
    if (isEmergencyStop) sysStatus = "EMERGENCY STOP HALTED";
    else if (isOverload) sysStatus = "OVERLOAD WARNING - REDUCE WEIGHT";
    else if (isMoving) sysStatus = (targetY - currentY > 0.0f) ? "MOVING UP..." : "MOVING DOWN...";
    else if (doorOpenAmount > 0.01f) sysStatus = "DOORS OPEN - BOARDING";

    drawText(50, 60, sysStatus, GLUT_BITMAP_HELVETICA_18);

    glColor3f(0.7f, 0.7f, 0.7f);
    drawText(50, 35, "CLICK: 5-TRIP CYCLE | 1-5: FLOOR | M: MODE | C: CABIN | P: PREDICTION");
    drawText(650, 75, "O: OPEN | X: CLOSE | B: OBSTRUCTION | L: OVERLOAD | A: ALARM");
    drawText(650, 50, "E: STOP | R: RESET | D: DIAGNOSTIC | DRAG MOUSE: ROTATE | Q: EXIT");

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

glViewport(0, 0, 700, 700);
float radX = camAngleX * 3.14159f / 180.0f;
float radY = camAngleY * 3.14159f / 180.0f;
float eyeX = camDistance * sinf(radX) * cosf(radY);
float eyeY = 2.0f + camDistance * sinf(radY);
float eyeZ = camDistance * cosf(radX) * cosf(radY);
gluLookAt(eyeX, eyeY, eyeZ,
0.0, 2.0, 0.0,
0.0, 1.0, 0.0);
drawShaft();
drawCabin();
glViewport(0, 0, 1200, 700);
drawDashboard();
glutSwapBuffers();
}
void update(int value) {
blinkCounter++;
if (isDiagnosticRunning) {
diagnosticTimer--;
if (diagnosticTimer == 0) {
isDiagnosticRunning = false;
motorTemp = 37.5f;
}
}
if (isAlarmActive && (blinkCounter % 30 == 0)) {
Beep(850, 120);
}
float speed = 0.025f;
if (travelMode == 1) speed = 0.015f; // Eco
if (travelMode == 2) speed = 0.045f; // Express
// 1. Door Animation Logic
if (doorsOpening) {
if (0.25f - doorOpenAmount > 0.001f) {
doorOpenAmount += 0.015f;
if (doorOpenAmount - 0.25f > 0.0f) doorOpenAmount = 0.25f;
} else if (doorWaitTimer != 0) {
doorWaitTimer--;
if (doorWaitTimer == 0 && !isObstruction) {
doorsOpening = false;
}
}
} else if (!isObstruction) {
if (doorOpenAmount > 0.0f) {
doorOpenAmount -= 0.015f;
if (0.001f - doorOpenAmount > 0.0f) {
doorOpenAmount = 0.0f;
}
}
}
// 2. Auto 5-Trip Cycle Dispatcher
if (demoTripsRemaining != 0 && !isMoving && doorOpenAmount == 0.0f && !doorsOpening && (0.01f - fabs(currentY - targetY) > 0.0f)) {
goingUpCycle = !goingUpCycle;
if (goingUpCycle) {
targetFloor = (currentFloor == 5) ? 4 : 5;
} else {
targetFloor = (currentFloor == 1) ? 2 : 1;
}
targetY = (float)(targetFloor - 1);
}
// 3. Elevator Movement Logic (Clean Step-and-Snap Up & Down)
if (!isEmergencyStop && !isOverload && !isObstruction && doorOpenAmount == 0.0f) {
float diff = targetY - currentY;
if (fabs(diff) - 0.001f > 0.0f) {
isMoving = true;
if (speed - fabs(diff) >= 0.0f) {
currentY = targetY;
currentFloor = targetFloor;
isMoving = false;
tripsCompleted++;
if (demoTripsRemaining != 0) {
demoTripsRemaining--;
}
if (predictionOn) {
predictedBusyFloor = (currentFloor % 5) + 1;
}
doorsOpening = true;
doorWaitTimer = 45;
doorCycles++;
Beep(600, 80);
} else if (diff > 0.0f) {
currentY += speed;
motorTemp += 0.004f;
} else {
currentY -= speed;
energyRecovered += 0.015f;
}
}
}
glutPostRedisplay();
glutTimerFunc(16, update, 0);
}
// --- MOUSE CLICK (STARTS 5-TRIP CYCLE) & DRAG (ROTATES CAMERA) ---
void mouseButton(int button, int state, int x, int y) {
if (button == GLUT_LEFT_BUTTON) {
if (state == GLUT_DOWN) {
isDragging = true;
lastMouseX = x;
lastMouseY = y;
clickStartX = x;
clickStartY = y;
} else {
isDragging = false;
if (8 - abs(x - clickStartX) > 0 && 8 - abs(y - clickStartY) > 0) {
if (!isEmergencyStop && !isOverload && !isObstruction) {
demoTripsRemaining = 5;
goingUpCycle = true;
targetFloor = 5;
targetY = 4.0f;
doorsOpening = false;
doorWaitTimer = 0;
}
}
}
}
}
void mouseMove(int x, int y) {
if (isDragging) {
camAngleX += (x - lastMouseX) * 0.5f;
camAngleY += (y - lastMouseY) * 0.5f;
if (camAngleY - 80.0f > 0.0f) camAngleY = 80.0f;
if (-30.0f - camAngleY > 0.0f) camAngleY = -30.0f;
lastMouseX = x;
lastMouseY = y;
}
}
// --- KEYBOARD CONTROLS ---
void keyboard(unsigned char key, int x, int y) {
if (key == '1' || key == '2' || key == '3' || key == '4' || key == '5') {
demoTripsRemaining = 0;
targetFloor = key - '0';
targetY = (float)(targetFloor - 1);
if (!isObstruction) {
doorsOpening = false;
doorWaitTimer = 0;
}
} else if (key == 'o' || key == 'O') {
if (!isMoving) {
if (!doorsOpening) doorCycles++;
doorsOpening = true;
doorWaitTimer = 0;
}
} else if (key == 'x' || key == 'X') {
if (!isObstruction) {
doorsOpening = false;
doorWaitTimer = 0;
}
} else if (key == 'b' || key == 'B') {
isObstruction = !isObstruction;
if (isObstruction) {
doorsOpening = true;
Beep(400, 150);
}
} else if (key == 'l' || key == 'L') {
isOverload = !isOverload;
if (isOverload) Beep(300, 200);
} else if (key == 'a' || key == 'A') {
isAlarmActive = !isAlarmActive;
} else if (key == 'e' || key == 'E') {
isEmergencyStop = !isEmergencyStop;
} else if (key == 'm' || key == 'M') {
travelMode = (travelMode + 1) % 3;
} else if (key == 'c' || key == 'C') {
cabinMode = (cabinMode + 1) % 3;
} else if (key == 'p' || key == 'P') {
predictionOn = !predictionOn;
} else if (key == 'd' || key == 'D') {
isDiagnosticRunning = true;
diagnosticTimer = 90;
} else if (key == 'r' || key == 'R') {
isEmergencyStop = false;
isOverload = false;
isObstruction = false;
isAlarmActive = false;
demoTripsRemaining = 0;
motorTemp = 38.2f;
} else if (key == 'q' || key == 'Q' || key == 27) {
exit(0);
}
}
void reshape(int w, int h) {
if (h == 0) h = 1;
glMatrixMode(GL_PROJECTION);
glLoadIdentity();
gluPerspective(45.0, 1.0, 0.1, 100.0);
glMatrixMode(GL_MODELVIEW);
}
int main(int argc, char** argv) {
glutInit(&argc, argv);
glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
glutInitWindowSize(1200, 700);
glutCreateWindow("SmartLift 3D - OpenGL / GLU Digital Twin");
glEnable(GL_DEPTH_TEST);
setupLighting();
glClearColor(0.03f, 0.04f, 0.06f, 1.0f);
glutDisplayFunc(display);
glutReshapeFunc(reshape);
glutKeyboardFunc(keyboard);
glutMouseFunc(mouseButton);
glutMotionFunc(mouseMove);
glutTimerFunc(16, update, 0);
glutMainLoop();
return 0;
}
