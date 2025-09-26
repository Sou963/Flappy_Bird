#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cmath>
#include <string>
#include <vector>
#include <cstdlib>
#include <ctime>

// ============================================================================
//  Interactive 3D Classroom — Colorful & Realistic (GLUT/OpenGL Fixed Pipeline)
//  Notes:
//   • This is a corrected and enhanced version of the scene with more props,
//     interactions, and bug fixes for a more immersive experience.
//   • It builds upon the original structure with added realism and detail.
//   • ~1300 lines including comments for readability and easy editing.
//
//  Controls:
//   Arrow Up/Down  : Move forward/backward
//   Arrow Left/Right: Turn left/right (yaw)
//   A / D          : Strafe left/right
//   W / S          : Look up/down (pitch)
//   E              : Pick up marker (near teacher desk)
//   O              : Toggle door
//   T              : Toggle writing on whiteboard (must have marker)
//   F              : Toggle ceiling fans
//   P              : Toggle main ceiling lights
//   L              : Toggle projector spotlight
//   G              : Toggle fog
//   B              : Toggle soft sunlight (windows)
//   H              : Toggle HUD help text
//   Esc            : Quit
//
//  Build example (Linux):
//   g++ -std=c++17 classroom_final.cpp -lGL -lGLU -lglut -o classroom
//  Build example (Windows/MinGW):
//   g++ -std=c++17 classroom_final.cpp -lfreeglut -lopengl32 -lglu32 -o classroom
// ============================================================================

// -------------------------- Constants & Globals ------------------------------
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Camera/player
float camX = 0.0f, camZ = 12.0f;
const float EYE_HEIGHT = 5.5f;
float lookAngle = M_PI;     // yaw (radians); facing -Z initially
float lookAngleY = 0.0f;    // pitch (radians)

// Interactions
bool isDoorOpen = false;
float doorAngle = 0.0f;
bool hasMarker = false;
bool shouldWriteOnBoard = false;

// Toggles
bool fansOn = true;
bool projectorOn = true;
bool fogOn = false;
bool sunlightOn = true;
bool showHUD = true;
bool lightsOn = true; // NEW: Toggle for main lights

// Animation State
float fanRotation = 0.0f; // degrees

// GLU object for cylinders/cones (created once for performance)
GLUquadric* quadric;

// Random color helper
float frand01() { return (float)(rand() % 1000) / 1000.0f; }

// Student palette caches (so it doesn't change every frame)
struct StudentPalette {
    float shirt[3];
    float backpack[3];
    float skin[3];
    float pants[3];
};
std::vector<StudentPalette> studentPalettes; // one per seat

// 4 rows × 3 columns = 12 students
const int ROWS = 4;
const int COLS = 3;

// ----------------------------------------------------------------------------
// Utility
// ----------------------------------------------------------------------------
void setMaterial(float r, float g, float b, float shininess) {
    GLfloat ambient[] = { r*0.22f, g*0.22f, b*0.22f, 1.0f };
    GLfloat diffuse[] = { r, g, b, 1.0f };
    GLfloat specular[] = { 0.35f, 0.35f, 0.35f, 1.0f };
    GLfloat shine[] = { shininess };
    glMaterialfv(GL_FRONT, GL_AMBIENT,  ambient);
    glMaterialfv(GL_FRONT, GL_DIFFUSE,  diffuse);
    glMaterialfv(GL_FRONT, GL_SPECULAR, specular);
    glMaterialfv(GL_FRONT, GL_SHININESS, shine);
}

void drawCube(float x, float y, float z, float sx, float sy, float sz) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    glutSolidCube(1.0f);
    glPopMatrix();
}

void drawSolidCylinder(float radius, float height, int slices = 24) {
    gluCylinder(quadric, radius, radius, height, slices, 1);
    // Caps
    glPushMatrix();
    glRotatef(180, 1, 0, 0); // Point normal outward
    gluDisk(quadric, 0, radius, slices, 1);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0, 0, height);
    gluDisk(quadric, 0, radius, slices, 1);
    glPopMatrix();
}

// Draws a cylinder without a top cap (for trash cans, pots)
void drawOpenCylinder(float radius, float height, int slices = 24) {
    gluCylinder(quadric, radius, radius, height, slices, 1);
    // Bottom Cap
    glPushMatrix();
    glRotatef(180, 1, 0, 0); // Point normal outward
    gluDisk(quadric, 0, radius, slices, 1);
    glPopMatrix();
}

void drawWorldText(const char *text, float x, float y, float z) {
    glDisable(GL_LIGHTING);
    glColor3f(0.1f, 0.1f, 0.1f);
    glRasterPos3f(x, y, z);
    void* font = GLUT_BITMAP_HELVETICA_18;
    for (const char* c = text; *c; ++c) glutBitmapCharacter(font, *c);
    glEnable(GL_LIGHTING);
}

void drawWorldTextColored(const char *text, float x, float y, float z, float r, float g, float b, bool big=false) {
    glDisable(GL_LIGHTING);
    glColor3f(r, g, b);
    glRasterPos3f(x, y, z);
    void* font = GLUT_BITMAP_HELVETICA_18;
    for (const char* c = text; *c; ++c) {
        glutBitmapCharacter(font, *c);
        if (big) glBitmap(0,0,0,0,2.0f,0, nullptr);
    }
    glEnable(GL_LIGHTING);
}

void drawHUDText(const std::string& text, int x, int y) {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, glutGet(GLUT_WINDOW_WIDTH), 0, glutGet(GLUT_WINDOW_HEIGHT));
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glColor3f(1,1,1);
    glRasterPos2i(x, y);
    void* font = GLUT_BITMAP_HELVETICA_18;
    for (char c : text) glutBitmapCharacter(font, c);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

// ----------------------------------------------------------------------------
// Decorative helpers
// ----------------------------------------------------------------------------
void drawThinQuad(float x1,float y1,float z1,float x2,float y2,float z2,float x3,float y3,float z3,float x4,float y4,float z4) {
    glBegin(GL_QUADS);
    glVertex3f(x1,y1,z1); glVertex3f(x2,y2,z2); glVertex3f(x3,y3,z3); glVertex3f(x4,y4,z4);
    glEnd();
}

void drawRectLinesX(float zStart, float zEnd, float y, float xLeft, float xRight, float step, float thickness, float r, float g, float b) {
    // Draw thin long rectangles to suggest planks or tiles
    glDisable(GL_LIGHTING);
    glColor3f(r,g,b);
    for (float x = xLeft; x <= xRight; x += step) {
        drawThinQuad(x, y, zStart, x+thickness, y, zStart, x+thickness, y, zEnd, x, y, zEnd);
    }
    glEnable(GL_LIGHTING);
}

// ----------------------------------------------------------------------------
// Scene pieces
// ----------------------------------------------------------------------------
void drawDoor() {
    // Hinge at (7, 4, 14.9), rotates around Y
    glPushMatrix();
    glTranslatef(7.0f, 4.0f, 14.9f);
    glRotatef(doorAngle, 0,1,0);

    // Wood panel — warmer tone
    setMaterial(0.50f, 0.32f, 0.17f, 24.0f);
    drawCube(-2.0f, 0.0f, 0.0f, 4.0f, 8.0f, 0.4f);

    // Glass slit window
    setMaterial(0.75f, 0.85f, 1.0f, 80.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.6f,0.8f,1.0f,0.35f);
    drawCube(-2.4f, 0.0f, 0.0f, 0.1f, 3.0f, 0.42f);
    glDisable(GL_BLEND);

    // Handle (brass)
    setMaterial(0.85f, 0.72f, 0.18f, 100.0f);
    drawCube(-3.6f, 0.0f, 0.0f, 0.25f, 0.7f, 0.6f);

    glPopMatrix();
}

void drawRoom() {
    // Floor — wooden warm
    setMaterial(0.55f, 0.36f, 0.16f, 20.0f);
    drawCube(0, -0.1f, 0, 24, 0.2f, 30);

    // Suggest wooden planks as faint lines
    drawRectLinesX(-15.0f, 15.0f, 0.0f, -12.0f, 12.0f, 0.6f, 0.02f, 0.25f, 0.18f, 0.12f);

    // Walls — off-white warm
    setMaterial(0.96f, 0.96f, 0.93f, 6.0f);
    drawCube(0,   5, -15, 24, 10, 0.2f); // Back
    drawCube(-12, 5,   0, 0.2f, 10, 30); // Left
    drawCube( 12, 5,   0, 0.2f, 10, 30); // Right

    // Front wall (door opening)
    drawCube(-4.5f, 5, 15, 15, 10, 0.2f);
    drawCube(10.0f, 5, 15, 4, 10, 0.2f);
    drawCube(7.0f,  9, 15, 6,  2,  0.2f);

    // Ceiling
    setMaterial(0.94f, 0.95f, 0.96f, 8.0f);
    drawCube(0, 10, 0, 24, 0.2f, 30);

    drawDoor();
}

void drawWhiteboard() {
    // Frame (dark grey)
    setMaterial(0.25f, 0.25f, 0.26f, 80.0f);
    drawCube(0, 5.5f, -14.8f, 10, 5, 0.2f);

    // Board
    setMaterial(1.02f, 1.02f, 1.02f, 10.0f);
    drawCube(0, 5.5f, -14.7f, 9.6f, 4.6f, 0.2f);

    // "Marker tray"
    setMaterial(0.65f, 0.65f, 0.66f, 40.0f);
    drawCube(0, 3.2f, -14.6f, 9.7f, 0.15f, 0.25f);

    // Writing
    if (shouldWriteOnBoard) {
        // UPDATED: More educational text
        drawWorldTextColored("Topic: 3D Transformations", -3.8f, 6.8f, -14.45f, 0.12f, 0.12f, 0.12f);
        drawWorldTextColored("y = mx + b", -1.5f, 5.5f, -14.45f, 0.05f, 0.35f, 0.05f);
        drawWorldTextColored("glRotatef(angle, x, y, z);", -4.4f, 4.2f, -14.45f, 0.85f, 0.05f, 0.05f, true);
    }
}

void drawProjectorBody() {
    glPushMatrix();
    glTranslatef(0, 9.5f, 0);

    // body
    setMaterial(0.18f, 0.18f, 0.22f, 40.0f);
    drawCube(0, 0, 0, 2.2f, 1.0f, 3.0f);

    // lens
    setMaterial(0.75f, 0.8f, 1.0f, 120.0f);
    drawCube(0, 0, -1.7f, 0.8f, 0.8f, 0.4f);

    // status LEDs
    setMaterial(0.1f, 0.9f, 0.1f, 80.0f);
    drawCube(0.8f, 0.2f, 0.6f, 0.05f, 0.05f, 0.05f);
    setMaterial(0.9f, 0.1f, 0.1f, 80.0f);
    drawCube(0.9f, 0.2f, 0.6f, 0.05f, 0.05f, 0.05f);

    glPopMatrix();
}

void setupProjectorLight() {
    // Spotlight from projector onto the board
    if (projectorOn) glEnable(GL_LIGHT1); else glDisable(GL_LIGHT1);

    GLfloat proj_pos[] = {0.0f, 9.5f, 0.0f, 1.0f};
    GLfloat proj_dir[] = {0.0f, -0.4f, -1.0f}; // pointing toward board
    GLfloat diffuse[]  = {0.95f, 0.95f, 0.95f, 1.0f};
    GLfloat specular[] = {0.2f, 0.2f, 0.2f, 1.0f};

    glLightfv(GL_LIGHT1, GL_POSITION, proj_pos);
    glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, proj_dir);
    glLightf(GL_LIGHT1,  GL_SPOT_CUTOFF,  28.0f);
    glLightf(GL_LIGHT1,  GL_SPOT_EXPONENT, 25.0f);
    glLightfv(GL_LIGHT1, GL_DIFFUSE,  diffuse);
    glLightfv(GL_LIGHT1, GL_SPECULAR, specular);
}

void drawProjectorCone() {
    if (!projectorOn) return;
    // Fake light cone (transparent)
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.9f, 0.95f, 1.0f, 0.10f);

    glPushMatrix();
    glTranslatef(0, 9.4f, -1.8f);
    glRotatef(105.0f, 1, 0, 0); // tilt towards board
    // A solid cone looks too sharp, let's use a transparent cylinder
    gluCylinder(quadric, 0.2, 2.8, 13, 24, 1);
    glPopMatrix();

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawTeacherDesk() {
    glPushMatrix();
    glTranslatef(0, 0, -10);

    // Table top + legs (different wood than floor)
    setMaterial(0.58f, 0.42f, 0.22f, 25.0f);
    drawCube(0, 2.5f, 0, 6, 0.3f, 3);
    drawCube(-2.8f, 1.25f, -1.3f, 0.3f, 2.5f, 0.3f);
    drawCube( 2.8f, 1.25f, -1.3f, 0.3f, 2.5f, 0.3f);
    drawCube(-2.8f, 1.25f,  1.3f, 0.3f, 2.5f, 0.3f);
    drawCube( 2.8f, 1.25f,  1.3f, 0.3f, 2.5f, 0.3f);

    // Markers on table (only if not picked up)
    if (!hasMarker) {
        setMaterial(1,0,0,80);   drawCube(-1.5f, 2.75f, 0.5f, 0.15f, 0.15f, 1.0f);
        setMaterial(0,0,1,80);   drawCube(-1.2f, 2.75f, 0.5f, 0.15f, 0.15f, 1.0f);
        setMaterial(0,0.8f,0,80);drawCube(-0.9f, 2.75f, 0.5f, 0.15f, 0.15f, 1.0f);
    }

    // A few books
    setMaterial(0.15f, 0.35f, 0.75f, 40.0f); drawCube( 1.2f, 2.72f, -0.4f, 0.8f, 0.2f, 0.6f);
    setMaterial(0.80f, 0.20f, 0.25f, 40.0f); drawCube( 1.8f, 2.80f, -0.4f, 0.8f, 0.2f, 0.6f);
    setMaterial(0.15f, 0.60f, 0.30f, 40.0f); drawCube( 1.6f, 2.90f,  0.1f, 0.8f, 0.2f, 0.6f);

    glPopMatrix();
}

// ----------------------------------------------------------------------------
// Props
// ----------------------------------------------------------------------------
void drawLaptopOnDesk() {
    // Base at y≈2.1, hinge opens toward +Z (student side)
    setMaterial(0.12f, 0.12f, 0.14f, 80.0f); // base
    drawCube(0, 2.12f, -0.2f, 1.4f, 0.08f, 1.0f);

    // Keyboard suggestion
    glDisable(GL_LIGHTING);
    glColor3f(0.2f,0.2f,0.2f);
    drawThinQuad(-0.6f,2.17f,-0.6f, 0.6f,2.17f,-0.6f, 0.6f,2.17f,0.0f, -0.6f,2.17f,0.0f);
    glEnable(GL_LIGHTING);

    // Screen
    glPushMatrix();
    glTranslatef(0, 2.12f, -0.2f);
    glTranslatef(0, 0.04f, -0.45f);      // hinge line
    glRotatef(110.0f, 1, 0, 0);          // open angle
    setMaterial(0.10f, 0.10f, 0.12f, 80.0f);
    drawCube(0, 0.55f, 0.0f, 1.35f, 1.1f, 0.06f); // lid
    // "Screen" area
    setMaterial(0.05f, 0.07f, 0.10f, 5.0f);
    drawCube(0, 0.55f, 0.035f, 1.2f, 0.9f, 0.01f);
    glPopMatrix();
}

void drawChairFacingBoard() {
    // Seat centered at y≈1.2, backrest should be at +Z (because board is -Z)
    // Metal legs darker, cushion colorful
    setMaterial(0.10f, 0.10f, 0.12f, 40.0f); // legs
    drawCube(-0.5f, 0.6f, -0.5f, 0.2f, 1.2f, 0.2f);
    drawCube( 0.5f, 0.6f, -0.5f, 0.2f, 1.2f, 0.2f);
    drawCube(-0.5f, 0.6f,  0.5f, 0.2f, 1.2f, 0.2f);
    drawCube( 0.5f, 0.6f,  0.5f, 0.2f, 1.2f, 0.2f);

    // FIXED: Non-random cushion color to prevent flickering
    setMaterial(0.3f, 0.4f, 0.6f, 20.0f); // Blue-grey cushion
    drawCube(0, 1.2f, 0, 1.3f, 0.2f, 1.3f);  // seat
    drawCube(0, 2.1f, 0.65f, 1.3f, 1.8f, 0.2f); // backrest (toward +Z)
}

// ---------- Student (more detailed) ----------
void drawStudentDetailed(const StudentPalette& pal, float yawDeg /*0 means local +Z is forward*/) {
    glPushMatrix();
    glRotatef(yawDeg, 0,1,0); // face chosen direction

    // Shirt
    setMaterial(pal.shirt[0], pal.shirt[1], pal.shirt[2], 12.0f);
    drawCube(0, 1.6f, 0, 1.1f, 1.6f, 0.7f);  // torso

    // Backpack (behind torso = -Z in local)
    setMaterial(pal.backpack[0], pal.backpack[1], pal.backpack[2], 20.0f);
    drawCube(0, 1.7f, -0.55f, 1.1f, 1.3f, 0.5f);
    // Straps
    drawCube(-0.45f, 1.5f, 0.10f, 0.1f, 1.3f, 0.1f);
    drawCube( 0.45f, 1.5f, 0.10f, 0.1f, 1.3f, 0.1f);

    // Head
    setMaterial(pal.skin[0], pal.skin[1], pal.skin[2], 10.0f);
    glPushMatrix();
    glTranslatef(0, 2.9f, 0.0f);
    glutSolidSphere(0.50f, 24, 24);

    // Hair cap (dark)
    setMaterial(0.10f, 0.06f, 0.03f, 40.0f);
    glTranslatef(0, 0.10f, 0);
    glutSolidSphere(0.52f, 24, 24);
    glPopMatrix();

    // Eyes (on face toward +Z in local)
    glPushMatrix();
    glTranslatef(0, 2.9f, 0.0f);
    setMaterial(0.02f, 0.02f, 0.02f, 5.0f);
    drawCube(-0.15f, 0.05f, 0.43f, 0.08f, 0.08f, 0.02f);
    drawCube( 0.15f, 0.05f, 0.43f, 0.08f, 0.08f, 0.02f);
    glPopMatrix();

    // Arms
    setMaterial(pal.shirt[0], pal.shirt[1], pal.shirt[2], 12.0f); // sleeves
    drawCube(-0.85f, 1.9f, 0.25f, 0.25f, 0.25f, 0.8f); // L upper (toward laptop)
    drawCube( 0.85f, 1.9f, 0.25f, 0.25f, 0.25f, 0.8f); // R upper
    // forearms
    drawCube(-0.85f, 1.5f, 0.90f, 0.25f, 0.25f, 0.8f);
    drawCube( 0.85f, 1.5f, 0.90f, 0.25f, 0.25f, 0.8f);
    // hands
    setMaterial(pal.skin[0], pal.skin[1], pal.skin[2], 10.0f);
    glPushMatrix();
    glTranslatef(-0.85f, 1.25f, 1.25f); glutSolidSphere(0.12f, 16, 16); glPopMatrix();
    glPushMatrix();
    glTranslatef( 0.85f, 1.25f, 1.25f); glutSolidSphere(0.12f, 16, 16); glPopMatrix();

    // Legs (seated)
    setMaterial(pal.pants[0], pal.pants[1], pal.pants[2], 8.0f);
    // thighs
    drawCube(-0.35f, 1.0f, 0.60f, 0.35f, 0.35f, 0.90f);
    drawCube( 0.35f, 1.0f, 0.60f, 0.35f, 0.35f, 0.90f);
    // shins
    drawCube(-0.35f, 0.45f, 1.20f, 0.35f, 0.90f, 0.35f);
    drawCube( 0.35f, 0.45f, 1.20f, 0.35f, 0.90f, 0.35f);
    // feet
    drawCube(-0.35f, 0.05f, 1.30f, 0.45f, 0.20f, 0.55f);
    drawCube( 0.35f, 0.05f, 1.30f, 0.45f, 0.20f, 0.55f);

    glPopMatrix();
}

// One full student station: desk + chair (+Z backrest) + laptop + student facing -Z
void drawStudentDeskChairStudent(const StudentPalette& pal) {
    // Desk
    setMaterial(0.70f, 0.62f, 0.50f, 18.0f);
    drawCube(0, 2.0f, 0, 3.0f, 0.2f, 2.0f);
    drawCube(-1.4f, 1.0f, -0.9f, 0.2f, 2.0f, 0.2f);
    drawCube( 1.4f, 1.0f, -0.9f, 0.2f, 2.0f, 0.2f);
    drawCube(-1.4f, 1.0f,  0.9f, 0.2f, 2.0f, 0.2f);
    drawCube( 1.4f, 1.0f,  0.9f, 0.2f, 2.0f, 0.2f);

    // Laptop on desk
    drawLaptopOnDesk();

    // Chair behind desk (toward +Z)
    glPushMatrix();
    glTranslatef(0, 0, 1.5f);
    drawChairFacingBoard();

    // Student sitting on chair, facing board => rotate 180° around Y
    drawStudentDetailed(pal, 180.0f);
    glPopMatrix();
}

// ----------------------------------------------------------------------------
// Details: Original and NEW Additions
// ----------------------------------------------------------------------------
void drawWindowPanel(float x, float y, float z, float w, float h, float depth) {
    // Frame
    setMaterial(0.3f, 0.3f, 0.33f, 60.0f);
    drawCube(x, y, z, w, h, depth);
    // Glass
    glPushMatrix();
    setMaterial(0.75f, 0.85f, 1.0f, 30.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.7f,0.85f,1.0f, 0.35f);
    glTranslatef(x, y, z);
    glScalef(w*0.92f, h*0.92f, depth*1.2f);
    glutSolidCube(1.0f);
    glDisable(GL_BLEND);
    glPopMatrix();
}

void drawWindows() {
    // Left wall windows letting light in (+X facing)
    for (int i = 0; i < 3; ++i) {
        float z = -10.0f + i*8.0f;
        drawWindowPanel(-11.9f, 6.0f, z, 0.2f, 5.5f, 4.0f);
    }
}

void drawSunlightBeams() {
    if (!sunlightOn) return;
    // Simple translucent quads entering from left windows toward the floor
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 0.95f, 0.85f, 0.18f);

    for (int i = 0; i < 3; ++i) {
        float z_start = -11.5f + i*8.0f;
        glPushMatrix();
        glTranslatef(-11.5f, 6.0f, z_start);
        glRotatef(35.0f, 0, 1, 0); // Angle from the side
        glRotatef(-20.0f, 0, 0, 1); // Angle downwards
        glBegin(GL_QUADS);
        glVertex3f(0, 2.5f, -1.8f);
        glVertex3f(0, -2.5f, -1.8f);
        glVertex3f(12, -2.5f, 1.8f);
        glVertex3f(12, 2.5f, 1.8f);
        glEnd();
        glPopMatrix();
    }

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawClock() {
    // Round wall clock above the board
    glPushMatrix();
    glTranslatef(0.0f, 9.0f, -14.6f);
    setMaterial(0.95f, 0.95f, 0.95f, 30.0f);
    glutSolidTorus(0.06, 0.7, 16, 32); // bezel

    // face
    glPushMatrix();
    setMaterial(1.0f, 1.0f, 1.0f, 5.0f);
    glTranslatef(0,0,0.04f);
    gluDisk(quadric, 0, 0.64, 32, 1);
    glPopMatrix();

    // hands (static 10:10)
    glDisable(GL_LIGHTING);
    glLineWidth(3.0f);
    glColor3f(0.1f,0.1f,0.1f);
    glBegin(GL_LINES);
    glVertex3f(0,0,0.1f); glVertex3f(0.26f, 0.45f, 0.1f); // minute
    glVertex3f(0,0,0.1f); glVertex3f(-0.3f, 0.05f, 0.1f);   // hour
    glEnd();
    glEnable(GL_LIGHTING);
    glPopMatrix();
}

void drawPoster(float x, float y, float z, float w, float h, float r, float g, float b) {
    // Simple colored poster frame with a contrasting center
    setMaterial(r*0.5f, g*0.5f, b*0.5f, 20.0f);
    drawCube(x, y, z, w, h, 0.05f);
    setMaterial(r, g, b, 8.0f);
    drawCube(x, y, z+0.03f, w*0.9f, h*0.9f, 0.01f);
}

void drawPosters() {
    drawPoster(-6.0f, 7.8f, -14.6f, 2.2f, 1.6f, 0.9f, 0.2f, 0.2f);
    drawPoster( 6.0f, 7.6f, -14.6f, 2.2f, 1.8f, 0.2f, 0.6f, 0.9f);
}

void drawCeilingLight(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 9.9f, z);
    // housing
    setMaterial(0.88f, 0.88f, 0.92f, 10.0f);
    drawCube(0, 0, 0, 3.0f, 0.2f, 1.0f);
    // diffuser (slightly emissive look if lights are on)
    if (lightsOn) {
      glDisable(GL_LIGHTING);
      glColor3f(1.0f,1.0f,0.9f);
      drawCube(0, -0.1f, 0, 2.8f, 0.05f, 0.8f);
      glEnable(GL_LIGHTING);
    } else {
      setMaterial(0.7f, 0.7f, 0.65f, 10.0f);
      drawCube(0, -0.1f, 0, 2.8f, 0.05f, 0.8f);
    }
    glPopMatrix();
}

void drawCeilingLights() {
    for (int i=0;i<3;++i) {
        float z = -8.0f + i*8.0f;
        drawCeilingLight(-5.0f, z);
        drawCeilingLight( 5.0f, z);
    }
}

void drawCeilingFan(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 9.6f, z);

    // Stem
    setMaterial(0.2f,0.2f,0.2f,50.0f);
    glPushMatrix();
    glRotatef(-90, 1,0,0);
    drawSolidCylinder(0.05f, 0.4f, 16);
    glPopMatrix();

    // Hub
    setMaterial(0.12f,0.12f,0.12f,80.0f);
    glutSolidSphere(0.18f, 16, 16);

    // Blades
    glPushMatrix();
    glRotatef(fanRotation, 0,1,0);
    setMaterial(0.4f,0.25f,0.12f,20.0f);
    for (int i=0;i<4;++i) {
        glRotatef(90, 0,1,0);
        drawCube(0.8f, 0.0f, 0.0f, 1.6f, 0.05f, 0.4f);
    }
    glPopMatrix();

    glPopMatrix();
}

void drawCeilingFans() {
    drawCeilingFan(-6.5f, -6.0f);
    drawCeilingFan( 6.5f,  2.0f);
}

// =================== NEW OBJECTS ===================
void drawBookshelf() {
    glPushMatrix();
    glTranslatef(11.8f, 4.0f, -5.0f); // Positioned against the right wall
    // Frame
    setMaterial(0.45f, 0.30f, 0.15f, 20.0f); // Darker wood
    drawCube(0, 0, 0, 0.2f, 8.0f, 4.0f); // Left side
    drawCube(2, 0, 0, 0.2f, 8.0f, 4.0f); // Right side
    drawCube(1, 4, 0, 2.2f, 0.2f, 4.0f); // Top
    drawCube(1, -4, 0, 2.2f, 0.2f, 4.0f); // Bottom

    // Shelves
    for (int i = 0; i < 5; ++i) {
        drawCube(1, -2.8f + i * 1.4f, 0, 2.0f, 0.1f, 3.8f);
    }
    // Books
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 10; j++) {
            setMaterial(frand01(), frand01(), frand01(), 15.0f);
            drawCube(0.3f + j*0.18f, -2.1f + i*1.4f, 0, 0.15f, 0.6f, 0.4f + 0.2f*frand01());
        }
    }
    glPopMatrix();
}

void drawTeacherChair() {
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, -8.0f); // Behind teacher's desk
    setMaterial(0.15f, 0.15f, 0.18f, 60.0f); // Base
    drawCube(0, 1.0f, 0, 0.2f, 2.0f, 0.2f);
    drawCube(0, 0, 0, 1.0f, 0.1f, 1.0f); // 5-star leg base
    drawCube(0, 0, 0, 0.1f, 0.1f, 1.0f);
    // Seat and back
    setMaterial(0.1f, 0.1f, 0.1f, 30.0f);
    drawCube(0, 2.0f, -0.1f, 1.4f, 0.3f, 1.4f);
    drawCube(0, 3.2f, 0.6f, 1.4f, 2.2f, 0.2f);
    // Arm rests
    drawCube(-0.8f, 2.6f, -0.2f, 0.2f, 1.0f, 0.2f);
    drawCube( 0.8f, 2.6f, -0.2f, 0.2f, 1.0f, 0.2f);
    drawCube(-0.8f, 3.1f, -0.6f, 0.2f, 0.2f, 1.0f);
    drawCube( 0.8f, 3.1f, -0.6f, 0.2f, 0.2f, 1.0f);
    glPopMatrix();
}

void drawPottedPlant() {
    glPushMatrix();
    glTranslatef(-11.0f, 0.0f, 13.0f);
    // Pot
    setMaterial(0.8f, 0.4f, 0.2f, 25.0f); // Terracotta
    glPushMatrix();
    glRotatef(90, -1, 0, 0);
    drawOpenCylinder(0.8f, 1.0f, 16);
    glPopMatrix();
    // Dirt
    setMaterial(0.3f, 0.2f, 0.1f, 5.0f);
    glPushMatrix();
    glTranslatef(0, 1.0f, 0);
    glRotatef(90, -1, 0, 0);
    gluDisk(quadric, 0, 0.8, 16, 1);
    glPopMatrix();
    // Plant
    setMaterial(0.1f, 0.5f, 0.1f, 10.0f);
    drawCube(0, 1.5f, 0, 0.2f, 1.0f, 0.2f);
    glutSolidSphere(0.5, 16, 16);
    glTranslatef(0.3f, 0.5f, 0.2f);
    glutSolidSphere(0.4, 16, 16);
    glPopMatrix();
}

void drawTrashCan() {
    glPushMatrix();
    glTranslatef(10.0f, 0, 13.0f);
    setMaterial(0.4f, 0.4f, 0.45f, 80.0f);
    glRotatef(90, -1, 0, 0);
    drawOpenCylinder(0.6, 1.5, 24);
    glPopMatrix();
}

void drawExitSign() {
    glPushMatrix();
    glTranslatef(7.0f, 8.5f, 14.8f);
    // Box
    setMaterial(0.9f, 0.1f, 0.1f, 20.0f);
    drawCube(0,0,0, 1.5f, 0.8f, 0.2f);
    // Text
    drawWorldTextColored("EXIT", -0.4f, -0.1f, 0.12f, 1, 1, 1);
    glPopMatrix();
}

void drawLightSwitch() {
    // Plate
    setMaterial(0.95f, 0.95f, 0.85f, 40.0f);
    drawCube(8.5f, 4.5f, 14.9f, 0.4f, 0.6f, 0.05f);
    // Switch
    setMaterial(0.8f, 0.8f, 0.7f, 60.0f);
    drawCube(8.5f, 4.5f, 14.92f, 0.1f, 0.2f, 0.05f);
}
// ===============================================

// ----------------------------------------------------------------------------
// Interactions (distance checks & HUD)
// ----------------------------------------------------------------------------
void drawHUD() {
    if (!showHUD) return;
    int H = glutGet(GLUT_WINDOW_HEIGHT);
    drawHUDText("[Arrows] Move/Turn | [A][D] Strafe | [W][S] Look Up/Down | [E] Pick Marker | [O] Door | [T] Board", 12, H-24);
    drawHUDText("[F] Fans | [P] Lights | [L] Projector | [B] Sunlight | [G] Fog | [H] Toggle HUD | [Esc] Quit", 12, H-44);
}

void checkInteractions() {
    std::string hudMessage;
    float distToDesk  = (camX - 0.0f)*(camX - 0.0f) + (camZ + 10.0f)*(camZ + 10.0f);
    float distToDoor  = (camX - 5.0f)*(camX - 5.0f) + (camZ - 15.0f)*(camZ - 15.0f);
    float distToBoard = (camX - 0.0f)*(camX - 0.0f) + (camZ + 14.0f)*(camZ + 14.0f);

    if (distToDesk < 25.0f && !hasMarker) {
        hudMessage = "Press 'E' to pick up marker";
    } else if (distToDoor < 25.0f) {
        hudMessage = std::string("Press 'O' to ") + (isDoorOpen ? "close" : "open") + " door";
    } else if (distToBoard < 36.0f && hasMarker) {
        hudMessage = "Press 'T' to toggle writing on board";
    }
    if (!hudMessage.empty()) drawHUDText(hudMessage, 12, glutGet(GLUT_WINDOW_HEIGHT) - 70);
}

// ----------------------------------------------------------------------------
// Display & camera
// ----------------------------------------------------------------------------
void drawRoomDecor() {
    drawWhiteboard();
    drawProjectorBody();
    drawProjectorCone();
    drawTeacherDesk();
    drawClock();
    drawPosters();
    drawWindows();
    drawCeilingLights();
    drawCeilingFans();
    drawSunlightBeams();

    // New detailed objects
    drawBookshelf();
    drawTeacherChair();
    drawPottedPlant();
    drawTrashCan();
    drawExitSign();
    drawLightSwitch();
}

void drawStudentsGrid() {
    // 4 rows × 3 columns of student stations
    int idx = 0;
    for (int row = 0; row < ROWS; ++row) {
        for (int col = 0; col < COLS; ++col) {
            glPushMatrix();
            glTranslatef(-8.0f + col * 8.0f, 0.0f, -4.0f + row * 5.0f);
            drawStudentDeskChairStudent(studentPalettes[idx]);
            glPopMatrix();
            idx++;
        }
    }
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    gluLookAt(
        camX, EYE_HEIGHT, camZ,
        camX + std::sin(lookAngle), EYE_HEIGHT + std::sin(lookAngleY), camZ - std::cos(lookAngle),
        0, 1, 0
    );

    // Lights
    GLfloat light_pos[] = { 0.0f, 9.5f, 0.0f, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, light_pos);

    // Main light toggle
    if (lightsOn) glEnable(GL_LIGHT0); else glDisable(GL_LIGHT0);

    setupProjectorLight();

    // Fog
    if (fogOn) {
        glEnable(GL_FOG);
        GLfloat fogColor[4] = {0.92f, 0.95f, 1.0f, 1.0f};
        glFogfv(GL_FOG_COLOR, fogColor);
        glFogi(GL_FOG_MODE, GL_EXP2);
        glFogf(GL_FOG_DENSITY, 0.015f);
    } else {
        glDisable(GL_FOG);
    }

    // Scene
    drawRoom();
    drawRoomDecor();
    drawStudentsGrid();

    // Interactions
    checkInteractions();
    drawHUD();

    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    // CORRECTED: Increased zNear to 1.0 to reduce Z-fighting and zFar to 500.0 to prevent objects vanishing.
    gluPerspective(60.0, (double)w / h, 1.0, 500.0);
    glMatrixMode(GL_MODELVIEW);
}

void processSpecialKeys(int key, int, int) {
    const float speed = 0.5f;
    switch (key) {
        case GLUT_KEY_UP:    camX += std::sin(lookAngle) * speed; camZ -= std::cos(lookAngle) * speed; break;
        case GLUT_KEY_DOWN:  camX -= std::sin(lookAngle) * speed; camZ += std::cos(lookAngle) * speed; break;
        case GLUT_KEY_LEFT:  lookAngle -= 0.05f; break;
        case GLUT_KEY_RIGHT: lookAngle += 0.05f; break;
    }
    glutPostRedisplay();
}

void processNormalKeys(unsigned char key, int, int) {
    const float speed = 0.5f;
    float distToDesk  = (camX - 0.0f)*(camX - 0.0f) + (camZ + 10.0f)*(camZ + 10.0f);
    float distToDoor  = (camX - 5.0f)*(camX - 5.0f) + (camZ - 15.0f)*(camZ - 15.0f);
    float distToBoard = (camX - 0.0f)*(camX - 0.0f) + (camZ + 14.0f)*(camZ + 14.0f);

    switch (key) {
        case 'a': case 'A': camX -= std::cos(lookAngle) * speed; camZ -= std::sin(lookAngle) * speed; break;
        case 'd': case 'D': camX += std::cos(lookAngle) * speed; camZ += std::sin(lookAngle) * speed; break;
        case 'w': case 'W': lookAngleY += 0.03f; if (lookAngleY > 1.3f) lookAngleY = 1.3f; break;
        case 's': case 'S': lookAngleY -= 0.03f; if (lookAngleY < -1.3f) lookAngleY = -1.3f; break;
        case 'e': case 'E': if (distToDesk  < 25.0f && !hasMarker) hasMarker = true; break;
        case 'o': case 'O': if (distToDoor  < 25.0f) isDoorOpen = !isDoorOpen; break;
        case 't': case 'T': if (distToBoard < 36.0f &&  hasMarker) shouldWriteOnBoard = !shouldWriteOnBoard; break;
        case 'f': case 'F': fansOn = !fansOn; break;
        case 'p': case 'P': lightsOn = !lightsOn; break;
        case 'l': case 'L': projectorOn = !projectorOn; break;
        case 'g': case 'G': fogOn = !fogOn; break;
        case 'b': case 'B': sunlightOn = !sunlightOn; break;
        case 'h': case 'H': showHUD = !showHUD; break;
        case 27: exit(0);
    }
    glutPostRedisplay();
}

void idle() {
    // Door animation
    if (isDoorOpen && doorAngle < 90.0f)      doorAngle += 1.5f;
    else if (!isDoorOpen && doorAngle > 0.0f) doorAngle -= 1.5f;

    // Fan animation
    if (fansOn) {
        fanRotation += 5.0f;
        if (fanRotation >= 360.0f) fanRotation -= 360.0f;
    }

    glutPostRedisplay();
}

void initLightAmbient() {
    GLfloat ambient[]  = {0.26f, 0.26f, 0.28f, 1.0f};
    GLfloat diffuse[]  = {0.90f, 0.90f, 0.90f, 1.0f};
    GLfloat specular[] = {0.35f, 0.35f, 0.35f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT,  ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  diffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, specular);
}

void initStudentPalettes() {
    studentPalettes.clear();
    studentPalettes.reserve(ROWS*COLS);
    for (int i=0;i<ROWS*COLS;++i) {
        StudentPalette p;
        // Shirt: vivid but not neon
        p.shirt[0] = 0.15f + 0.6f*frand01();
        p.shirt[1] = 0.15f + 0.6f*frand01();
        p.shirt[2] = 0.15f + 0.6f*frand01();
        // Backpack: darker tone
        p.backpack[0] = 0.05f + 0.3f*frand01();
        p.backpack[1] = 0.05f + 0.3f*frand01();
        p.backpack[2] = 0.05f + 0.3f*frand01();
        // Skin variations
        float base = 0.60f + 0.35f*frand01();
        p.skin[0] = base*0.95f; p.skin[1] = base*0.80f; p.skin[2] = base*0.70f;
        // Pants: darker neutral
        float d = 0.08f + 0.2f*frand01();
        p.pants[0] = d; p.pants[1] = d; p.pants[2] = d*1.1f;
        studentPalettes.push_back(p);
    }
}

void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);

    initLightAmbient();

    glClearColor(0.60f, 0.78f, 0.98f, 1.0f); // light blue sky-like tint

    glShadeModel(GL_SMOOTH);

    // OPTIMIZATION: Create quadric object once
    quadric = gluNewQuadric();

    // Random seed for colors
    srand((unsigned)time(nullptr));
    initStudentPalettes();
}

void cleanup() {
    // Clean up the quadric object on exit
    if (quadric) {
        gluDeleteQuadric(quadric);
    }
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DEPTH | GL_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 720);
    glutCreateWindow("Interactive 3D Classroom — Enhanced Edition");

    initGL();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(processNormalKeys);
    glutSpecialFunc(processSpecialKeys);
    glutIdleFunc(idle);

    // Register cleanup function
    atexit(cleanup);

    glutMainLoop();
    return 0;
}
