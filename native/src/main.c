#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 720
#define MAX_COVERS 16
#define MAX_PROJECTILES 48
#define TARGET_SCORE 5
#define ROUND_SECONDS 90.0f

typedef struct {
    char player_name[32];
    int control_mode; /* 0 mouse/keyboard, 1 gamepad */
    int vsync;
    int quality;      /* 0 low, 1 medium, 2 high */
    float sensitivity;
    int fullscreen;
} Settings;

typedef struct { float x, z, w, d, h; } Box;
typedef struct { float x, y, z; int hp; float fire; int strafe; float bob; } Enemy;
typedef struct { int active; int player_owned; float x, y, z, vx, vy, vz; float life; int bounces; float spin; } Projectile;

static Settings settings;
static SDL_Window *window;
static SDL_Gamepad *gamepad;
static int view_w = WINDOW_WIDTH;
static int view_h = WINDOW_HEIGHT;
static int in_menu = 1;
static int menu_item = 0;
static int game_started = 0;
static int round_over = 0;
static float player_x = -19.0f, player_z = 0.0f;
static float yaw = 1.5707963f; /* looking towards +X / the arena centre */
static float pitch = 0.0f;
static int health = 100, ammo = 6, player_score = 0, rival_score = 0;
static float round_left = ROUND_SECONDS, elapsed = 0.0f;
static float fire_cooldown = 0.0f, reload_time = 0.0f, invulnerable = 0.0f;
static int mouse_down = 0;
static unsigned int ice_texture = 0, wall_texture = 0;
static Enemy enemies[3];
static Projectile projectiles[MAX_PROJECTILES];
static const Box covers[MAX_COVERS] = {
    {-12.2f,-7.8f,4.2f,1.5f,1.5f}, {-12.2f,7.8f,4.2f,1.5f,1.5f},
    {12.2f,-7.8f,4.2f,1.5f,1.5f}, {12.2f,7.8f,4.2f,1.5f,1.5f},
    {-8.4f,-2.8f,1.8f,4.4f,2.0f}, {-8.4f,2.8f,1.8f,4.4f,2.0f},
    {8.4f,-2.8f,1.8f,4.4f,2.0f}, {8.4f,2.8f,1.8f,4.4f,2.0f},
    {-3.1f,-12.2f,5.2f,1.5f,1.5f}, {3.1f,-12.2f,5.2f,1.5f,1.5f},
    {-3.1f,12.2f,5.2f,1.5f,1.5f}, {3.1f,12.2f,5.2f,1.5f,1.5f},
    {0.0f,-16.8f,48.0f,0.8f,3.0f}, {0.0f,16.8f,48.0f,0.8f,3.0f},
    {-23.6f,0.0f,0.8f,35.0f,3.0f}, {23.6f,0.0f,0.8f,35.0f,3.0f}
};

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float distance2d(float ax, float az, float bx, float bz) { float dx=ax-bx, dz=az-bz; return sqrtf(dx*dx+dz*dz); }

static char *settings_path(void) {
    char *base = SDL_GetPrefPath("kanzlerphilippe", "Shellstrike");
    if (!base) { return SDL_strdup("Shellstrike-settings.ini"); }
    char *path = NULL;
    SDL_asprintf(&path, "%ssettings.ini", base);
    SDL_free(base);
    return path;
}

static void load_settings(void) {
    snprintf(settings.player_name, sizeof(settings.player_name), "Player");
    settings.control_mode = 0; settings.vsync = 1; settings.quality = 1;
    settings.sensitivity = 1.0f; settings.fullscreen = 0;
    char *path = settings_path(); if (!path) return;
    FILE *f = fopen(path, "r"); SDL_free(path); if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char key[64] = "", value[128] = "";
        if (sscanf(line, "%63[^=]=%127[^\n]", key, value) != 2) continue;
        if (!strcmp(key, "name") && value[0]) snprintf(settings.player_name, sizeof(settings.player_name), "%s", value);
        else if (!strcmp(key, "control")) settings.control_mode = clampf((float)atoi(value), 0, 1);
        else if (!strcmp(key, "vsync")) settings.vsync = atoi(value) != 0;
        else if (!strcmp(key, "quality")) settings.quality = (int)clampf((float)atoi(value), 0, 2);
        else if (!strcmp(key, "sensitivity")) settings.sensitivity = clampf(strtof(value, NULL), 0.25f, 2.5f);
        else if (!strcmp(key, "fullscreen")) settings.fullscreen = atoi(value) != 0;
    }
    fclose(f);
}

static void save_settings(void) {
    char *path = settings_path(); if (!path) return;
    FILE *f = fopen(path, "w"); SDL_free(path); if (!f) return;
    fprintf(f, "name=%s\ncontrol=%d\nvsync=%d\nquality=%d\nsensitivity=%.2f\nfullscreen=%d\n",
            settings.player_name, settings.control_mode, settings.vsync,
            settings.quality, settings.sensitivity, settings.fullscreen);
    fclose(f);
}

static void make_texture(unsigned int *tex, int wall) {
    unsigned char pixels[128 * 128 * 4];
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) {
        int cell = ((x / 16) + (y / 16)) & 1;
        int n = (x * 37 + y * 73 + x * y) & 31;
        int r, g, b;
        if (wall) { r = 205 + cell * 25 - n / 4; g = 232 + cell * 15 - n / 6; b = 238 - n / 8; if ((x % 32 == 0) || (y % 32 == 0)) { r -= 55; g -= 50; b -= 35; } }
        else { r = 148 + cell * 55 + n; g = 192 + cell * 35 + n / 2; b = 212 + cell * 25; if ((x % 32 == 0) && (y % 32 == 0)) { r = 235; g = 250; b = 252; } }
        unsigned char *p = &pixels[(y * 128 + x) * 4];
        p[0]=(unsigned char)clampf(r,0,255); p[1]=(unsigned char)clampf(g,0,255); p[2]=(unsigned char)clampf(b,0,255); p[3]=255;
    }
    glGenTextures(1, tex); glBindTexture(GL_TEXTURE_2D, *tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, settings.quality == 0 ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, settings.quality == 0 ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

static void rect2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r,g,b,a); glBegin(GL_QUADS);
    glVertex2f(x,y); glVertex2f(x+w,y); glVertex2f(x+w,y+h); glVertex2f(x,y+h); glEnd();
}

static const unsigned char *glyph(char c, int row) {
    static const unsigned char A[7]={14,17,17,31,17,17,17}, B[7]={30,17,17,30,17,17,30}, C[7]={14,17,16,16,16,17,14};
    static const unsigned char D[7]={28,18,17,17,17,18,28}, E[7]={31,16,16,30,16,16,31}, F[7]={31,16,16,30,16,16,16};
    static const unsigned char G[7]={14,17,16,23,17,17,15}, H[7]={17,17,17,31,17,17,17}, I[7]={14,4,4,4,4,4,14};
    static const unsigned char J[7]={7,2,2,2,2,18,12}, K[7]={17,18,20,24,20,18,17}, L[7]={16,16,16,16,16,16,31};
    static const unsigned char M[7]={17,27,21,21,17,17,17}, N[7]={17,25,21,19,17,17,17}, O[7]={14,17,17,17,17,17,14};
    static const unsigned char P[7]={30,17,17,30,16,16,16}, Q[7]={14,17,17,17,21,18,13}, R[7]={30,17,17,30,20,18,17};
    static const unsigned char S[7]={15,16,16,14,1,1,30}, T[7]={31,4,4,4,4,4,4}, U[7]={17,17,17,17,17,17,14};
    static const unsigned char V[7]={17,17,17,17,17,10,4}, W[7]={17,17,17,21,21,27,17}, X[7]={17,10,4,4,4,10,17};
    static const unsigned char Y[7]={17,17,10,4,4,4,4}, Z[7]={31,2,4,8,16,16,31};
    static const unsigned char ZERO[7]={14,17,19,21,25,17,14}, ONE[7]={4,12,4,4,4,4,14}, TWO[7]={14,17,1,6,8,16,31};
    static const unsigned char THREE[7]={14,17,1,6,1,17,14}, FOUR[7]={2,6,10,18,31,2,2}, FIVE[7]={31,16,30,1,1,17,14};
    static const unsigned char SIX[7]={6,8,16,30,17,17,14}, SEVEN[7]={31,1,2,4,8,8,8}, EIGHT[7]={14,17,17,14,17,17,14};
    static const unsigned char NINE[7]={14,17,17,15,1,2,12}, COLON[7]={0,4,0,0,0,4,0}, SLASH[7]={1,1,2,4,8,16,16};
    static const unsigned char MINUS[7]={0,0,0,31,0,0,0}, UNDER[7]={0,0,0,0,0,0,31}, DOT[7]={0,0,0,0,0,4,4};
    static const unsigned char PLUS[7]={0,4,4,31,4,4,0}, PCT[7]={24,25,2,4,8,19,3}, SPACE[7]={0,0,0,0,0,0,0};
    const unsigned char *g = SPACE;
    switch (toupper((unsigned char)c)) {
        case 'A': g=A;break; case 'B': g=B;break; case 'C': g=C;break; case 'D': g=D;break; case 'E': g=E;break; case 'F': g=F;break; case 'G': g=G;break; case 'H': g=H;break; case 'I': g=I;break; case 'J': g=J;break; case 'K': g=K;break; case 'L': g=L;break; case 'M': g=M;break; case 'N': g=N;break; case 'O': g=O;break; case 'P': g=P;break; case 'Q': g=Q;break; case 'R': g=R;break; case 'S': g=S;break; case 'T': g=T;break; case 'U': g=U;break; case 'V': g=V;break; case 'W': g=W;break; case 'X': g=X;break; case 'Y': g=Y;break; case 'Z': g=Z;break;
        case '0': g=ZERO;break; case '1': g=ONE;break; case '2': g=TWO;break; case '3': g=THREE;break; case '4': g=FOUR;break; case '5': g=FIVE;break; case '6': g=SIX;break; case '7': g=SEVEN;break; case '8': g=EIGHT;break; case '9': g=NINE;break;
        case ':': g=COLON;break; case '/': g=SLASH;break; case '-': g=MINUS;break; case '_': g=UNDER;break; case '.': g=DOT;break; case '+': g=PLUS;break; case '%': g=PCT;break;
    }
    return &g[row];
}

static void draw_text(const char *text, float x, float y, float scale, float r, float g, float b) {
    for (int i = 0; text[i]; i++) {
        for (int row = 0; row < 7; row++) {
            unsigned char bits = *glyph(text[i], row);
            for (int col = 0; col < 5; col++) if (bits & (16 >> col)) rect2d(x + i * 6 * scale + col * scale, y + row * scale, scale * 0.82f, scale * 0.82f, r, g, b, 1.0f);
        }
    }
}
static float text_width(const char *text, float scale) { return (float)strlen(text) * 6.0f * scale; }

static void use_ortho(void) {
    SDL_GetWindowSizeInPixels(window, &view_w, &view_h);
    if (view_w <= 0) view_w = WINDOW_WIDTH;
    if (view_h <= 0) view_h = WINDOW_HEIGHT;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, view_w, view_h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity(); glViewport(0,0,view_w,view_h);
}

static int hits_cover(float x, float z, float radius) {
    if (x < -23.2f + radius || x > 23.2f - radius || z < -16.6f + radius || z > 16.6f - radius) return 1;
    for (int i = 0; i < 12; i++) {
        const Box *b = &covers[i];
        float nx = clampf(x, b->x-b->w/2, b->x+b->w/2), nz = clampf(z, b->z-b->d/2, b->z+b->d/2);
        float dx=x-nx, dz=z-nz;
        if (dx*dx+dz*dz < radius*radius) return 1;
    }
    return 0;
}
static void move_circle(float *x, float *z, float dx, float dz, float radius) {
    if (!hits_cover(*x+dx, *z, radius)) *x += dx;
    if (!hits_cover(*x, *z+dz, radius)) *z += dz;
}

static void draw_box(float x, float y, float z, float sx, float sy, float sz, float r, float g, float b, unsigned int tex, float yaw_deg) {
    glPushMatrix(); glTranslatef(x,y,z); if (yaw_deg) glRotatef(yaw_deg,0,1,0);
    glColor3f(r,g,b);
    if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); } else glDisable(GL_TEXTURE_2D);
    float hx=sx/2, hy=sy/2, hz=sz/2;
    float verts[6][4][3] = {
        {{-hx,-hy,-hz},{hx,-hy,-hz},{hx,hy,-hz},{-hx,hy,-hz}},
        {{-hx,-hy,hz},{-hx,hy,hz},{hx,hy,hz},{hx,-hy,hz}},
        {{-hx,-hy,hz},{-hx,-hy,-hz},{-hx,hy,-hz},{-hx,hy,hz}},
        {{hx,-hy,-hz},{hx,-hy,hz},{hx,hy,hz},{hx,hy,-hz}},
        {{-hx,hy,-hz},{hx,hy,-hz},{hx,hy,hz},{-hx,hy,hz}},
        {{-hx,-hy,hz},{hx,-hy,hz},{hx,-hy,-hz},{-hx,-hy,-hz}}
    };
    glBegin(GL_QUADS);
    for (int f=0;f<6;f++) { glTexCoord2f(0,0); glVertex3f(verts[f][0][0],verts[f][0][1],verts[f][0][2]); glTexCoord2f(1,0); glVertex3f(verts[f][1][0],verts[f][1][1],verts[f][1][2]); glTexCoord2f(1,1); glVertex3f(verts[f][2][0],verts[f][2][1],verts[f][2][2]); glTexCoord2f(0,1); glVertex3f(verts[f][3][0],verts[f][3][1],verts[f][3][2]); }
    glEnd(); glPopMatrix(); glDisable(GL_TEXTURE_2D);
}

static void draw_sphere(float x,float y,float z,float radius,float r,float g,float b) {
    glDisable(GL_TEXTURE_2D); glColor3f(r,g,b);
    const int slices=10, rings=7;
    glBegin(GL_QUADS);
    for (int i=0;i<rings;i++) for (int j=0;j<slices;j++) {
        float a1=(float)j/slices*6.28318f, a2=(float)(j+1)/slices*6.28318f;
        float p1=-1.5708f+(float)i/rings*3.14159f, p2=-1.5708f+(float)(i+1)/rings*3.14159f;
        float v[4][3]={{cosf(p1)*cosf(a1),sinf(p1),cosf(p1)*sinf(a1)},{cosf(p1)*cosf(a2),sinf(p1),cosf(p1)*sinf(a2)},{cosf(p2)*cosf(a2),sinf(p2),cosf(p2)*sinf(a2)},{cosf(p2)*cosf(a1),sinf(p2),cosf(p2)*sinf(a1)}};
        for(int k=0;k<4;k++) glVertex3f(x+v[k][0]*radius,y+v[k][1]*radius,z+v[k][2]*radius);
    }
    glEnd();
}

static void draw_enemy_model(const Enemy *e, int index) {
    float face = atan2f(player_x-e->x, player_z-e->z) * 57.2958f;
    float bob = sinf(e->bob) * 0.04f;
    float cr = index==0?1.0f:index==1?0.62f:1.0f;
    float cg = index==0?0.48f:index==1?0.52f:0.7f;
    float cb = index==0?0.45f:index==1?1.0f:0.35f;
    draw_box(e->x,0.25f+bob,e->z,0.28f,0.5f,0.28f,0.13f,0.18f,0.2f,0,face-90);
    draw_box(e->x,0.25f+bob,e->z,0.28f,0.5f,0.28f,0.13f,0.18f,0.2f,0,face-90);
    draw_box(e->x,0.83f+bob,e->z,0.78f,0.72f,0.46f,cr,cg,cb,0,face);
    draw_sphere(e->x,1.48f+bob,e->z,0.34f,1.0f,0.82f,0.62f);
    draw_sphere(e->x + sinf(face*0.0174533f)*0.3f,1.52f+bob,e->z + cosf(face*0.0174533f)*0.3f,0.1f,0.12f,0.16f,0.18f);
    if (index != 1) {
        float ex=sinf(face*0.0174533f)*0.2f, ez=cosf(face*0.0174533f)*0.2f;
        float px=cosf(face*0.0174533f)*0.23f, pz=-sinf(face*0.0174533f)*0.23f;
        draw_box(e->x+px+ex,1.86f+bob,e->z+pz+ez,0.14f,0.32f,0.14f,cr,cg,cb,0,face);
        draw_box(e->x-px+ex,1.86f+bob,e->z-pz+ez,0.14f,0.32f,0.14f,cr,cg,cb,0,face);
    }
    draw_box(e->x - sinf(face*0.0174533f)*0.32f,1.0f+bob,e->z - cosf(face*0.0174533f)*0.32f,0.52f,0.56f,0.2f,0.24f,0.55f,0.24f,wall_texture,face);
}

static void reset_round(void) {
    health=100; ammo=6; player_score=0; rival_score=0; round_left=ROUND_SECONDS; elapsed=0; round_over=0; invulnerable=0;
    player_x=-19.0f; player_z=0.0f; yaw=1.5707963f; pitch=0;
    memset(projectiles,0,sizeof(projectiles));
    float spots[3][2]={{16,-7},{18,0},{16,7}};
    for(int i=0;i<3;i++){enemies[i].x=spots[i][0];enemies[i].z=spots[i][1];enemies[i].y=0;enemies[i].hp=3;enemies[i].fire=1.2f+(float)i*0.5f;enemies[i].strafe=(i%2? -1:1);enemies[i].bob=(float)i;}
}

static void spawn_projectile(int owned,float x,float y,float z,float vx,float vy,float vz) {
    for(int i=0;i<MAX_PROJECTILES;i++) if(!projectiles[i].active){
        projectiles[i]=(Projectile){1,owned,x,y,z,vx,vy,vz,3.0f,1,0};
        return;
    }
}

static void apply_settings_to_window(void) {
    SDL_SetWindowFullscreen(window, settings.fullscreen != 0);
    SDL_GL_SetSwapInterval(settings.vsync ? 1 : 0);
    save_settings();
}

static void start_game(void) {
    if (!game_started) reset_round();
    game_started=1; in_menu=0; round_over=0;
    if (settings.control_mode==0) SDL_SetWindowRelativeMouseMode(window, true);
    else SDL_SetWindowRelativeMouseMode(window, false);
}

static void adjust_menu(int direction) {
    static const char *qualities[3]={"LOW","MEDIUM","HIGH"};
    (void)qualities;
    if (menu_item==1) settings.control_mode = 1-settings.control_mode;
    else if (menu_item==2) settings.sensitivity = clampf(settings.sensitivity + 0.1f*direction,0.25f,2.5f);
    else if (menu_item==3) settings.quality = (settings.quality+direction+3)%3;
    else if (menu_item==4) settings.vsync = 1-settings.vsync;
    else if (menu_item==5) settings.fullscreen = 1-settings.fullscreen;
    else if (menu_item==6) { start_game(); return; }
    else if (menu_item==7) { SDL_Event e={0}; e.type=SDL_EVENT_QUIT; SDL_PushEvent(&e); return; }
    apply_settings_to_window();
}

static void draw_menu(void) {
    glClearColor(0.03f,0.07f,0.11f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    use_ortho(); glDisable(GL_DEPTH_TEST);
    char sens[64]; snprintf(sens,sizeof(sens),"SENSITIVITY %d%%",(int)(settings.sensitivity*100.0f));
    char namebuf[96]; snprintf(namebuf,sizeof(namebuf),"PLAYER NAME %s%s",settings.player_name,menu_item==0?"_":"");
    const char *items[8];
    items[0]=namebuf;
    items[1]=settings.control_mode==0?"CONTROLS MOUSE + KEYBOARD":"CONTROLS GAMEPAD";
    items[2]=sens;
    items[3]=settings.quality==0?"GRAPHICS LOW":settings.quality==1?"GRAPHICS MEDIUM":"GRAPHICS HIGH";
    items[4]=settings.vsync?"VSYNC ON":"VSYNC OFF";
    items[5]=settings.fullscreen?"FULLSCREEN ON":"FULLSCREEN OFF";
    items[6]="PLAY";
    items[7]="QUIT";
    const char *title="SHELLSTRIKE";
    draw_text(title,(view_w-text_width(title,7))/2,72,7,0.55f,0.9f,1.0f);
    const char *sub="FROST ARENA";
    draw_text(sub,(view_w-text_width(sub,3))/2,132,3,0.75f,0.85f,0.9f);
    for(int i=0;i<8;i++){
        float y=190+i*52; float w=text_width(items[i],3.1f)+44;
        if(i==menu_item) rect2d((view_w-w)/2,y-13,w,48,0.2f,0.55f,0.65f,0.22f);
        draw_text(items[i],(view_w-text_width(items[i],3.1f))/2,y,3.1f,i==menu_item?1:0.72f,i==menu_item?1:0.82f,i==menu_item?0.85f:0.9f);
    }
    const char *help="UP DOWN + ENTER - TYPE NAME ON FIRST LINE";
    draw_text(help,(view_w-text_width(help,2))/2,650,2,0.45f,0.6f,0.68f);
}

static void draw_game(void) {
    SDL_GetWindowSizeInPixels(window, &view_w, &view_h);
    if (view_w <= 0) view_w = WINDOW_WIDTH;
    if (view_h <= 0) view_h = WINDOW_HEIGHT;
    glViewport(0,0,view_w,view_h);
    glDisable(GL_LIGHTING);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.62f,0.78f,0.84f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    float aspect=(float)view_w/(float)view_h;
    glFrustum(-aspect*0.062f,aspect*0.062f,-0.062f,0.062f,0.08f,120);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glRotatef(yaw*57.2958f,0,1,0); glRotatef(pitch*57.2958f,1,0,0);
    glTranslatef(-player_x,-1.65f,-player_z);

    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,ice_texture); glColor3f(1,1,1);
    glBegin(GL_QUADS); glTexCoord2f(0,0);glVertex3f(-24,0,-18); glTexCoord2f(12,0);glVertex3f(24,0,-18); glTexCoord2f(12,9);glVertex3f(24,0,18); glTexCoord2f(0,9);glVertex3f(-24,0,18); glEnd();
    glDisable(GL_TEXTURE_2D);

    for(int i=0;i<16;i++){const Box*b=&covers[i]; draw_box(b->x,b->h/2,b->z,b->w,b->h,b->d,1,1,1,wall_texture,0);}
    for(int i=0;i<3;i++) draw_enemy_model(&enemies[i],i);

    for(int i=0;i<MAX_PROJECTILES;i++) if(projectiles[i].active){
        Projectile*p=&projectiles[i]; p->spin+=0.12f;
        glPushMatrix(); glTranslatef(p->x,p->y,p->z); glRotatef(p->spin,0,1,0);
        glColor3f(p->player_owned?0.55f:1.0f,p->player_owned?0.95f:0.55f,0.3f);
        glBegin(GL_QUADS);
        float s=0.24f; float v[8][3]={{-s,-s,-s},{s,-s,-s},{s,s,-s},{-s,s,-s},{-s,-s,s},{s,-s,s},{s,s,s},{-s,s,s}};
        int faces[6][4]={{0,1,2,3},{5,4,7,6},{4,0,3,7},{1,5,6,2},{3,2,6,7},{4,5,1,0}};
        for(int f=0;f<6;f++){for(int k=0;k<4;k++)glVertex3f(v[faces[f][k]][0],v[faces[f][k]][1],v[faces[f][k]][2]);}
        glEnd(); glPopMatrix();
    }

    use_ortho();
    char hud[128]; snprintf(hud,sizeof(hud),"%s  HP %d  SHELLS %d",settings.player_name,health,ammo);
    char score[128]; snprintf(score,sizeof(score),"SCORE %02d : %02d  TIME %02d",player_score,rival_score,(int)ceilf(round_left));
    draw_text(hud,28,view_h-52,3,0.9f,1,0.95f);
    float sw=text_width(score,3); draw_text(score,view_w-sw-28,view_h-52,3,0.9f,1,0.95f);
    rect2d(view_w/2-10,view_h/2,20,1,0.9f,1,1,0.9f);
    rect2d(view_w/2,view_h/2-10,1,20,0.9f,1,1,0.9f);
    if (round_over) {
        rect2d(0,0,view_w,view_h,0.02f,0.05f,0.08f,0.72f);
        const char *msg=player_score>=TARGET_SCORE?"VICTORY":rival_score>=TARGET_SCORE?"DEFEAT":"TIME UP";
        char line[128]; snprintf(line,sizeof(line),"%s  %02d : %02d",msg,player_score,rival_score);
        draw_text(line,(view_w-text_width(line,5))/2,300,5,1,1,0.8f);
        const char *again="ESC FOR SETTINGS - RESTART FROM MENU";
        draw_text(again,(view_w-text_width(again,2.5f))/2,380,2.5f,0.8f,0.9f,0.95f);
    }
    glDisable(GL_LIGHTING);
}

static void update_projectiles(float dt) {
    for(int i=0;i<MAX_PROJECTILES;i++){
        Projectile*p=&projectiles[i]; if(!p->active) continue;
        float px=p->x, pz=p->z;
        p->x+=p->vx*dt; p->y+=p->vy*dt; p->z+=p->vz*dt; p->life-=dt;
        int bounce=0;
        if(p->x<-23||p->x>23){p->vx*=-1;p->x=px;bounce=1;}
        if(p->z<-17||p->z>17){p->vz*=-1;p->z=pz;bounce=1;}
        for(int c=0;c<12 && !bounce;c++){const Box*b=&covers[c]; if(p->y<b->h && fabsf(p->x-b->x)<b->w/2+0.2f && fabsf(p->z-b->z)<b->d/2+0.2f){float dx=fabsf(px-b->x)-b->w/2, dz=fabsf(pz-b->z)-b->d/2; if(dx>dz)p->vx*=-1;else p->vz*=-1; p->x=px;p->z=pz;bounce=1;}}
        if(bounce){ if(p->bounces<=0)p->active=0; else p->bounces--; }
        if(!p->active) continue;
        if(p->player_owned){
            for(int e=0;e<3;e++){Enemy*en=&enemies[e]; if(distance2d(p->x,p->z,en->x,en->z)<0.95f && p->y<2.1f){p->active=0;en->hp--; if(en->hp<=0){player_score++; en->x=16+(e-1)*2; en->z=(e-1)*7; en->hp=3;} break;}}
        } else if(invulnerable<=0 && distance2d(p->x,p->z,player_x,player_z)<0.9f && p->y<2.4f){
            p->active=0; health-=34; invulnerable=1.1f;
            if(health<=0){rival_score++; health=100; player_x=-19; player_z=0; invulnerable=1.8f;}
        }
        if(p->life<=0) p->active=0;
    }
}

static void update_game(float dt) {
    if(round_over) return;
    elapsed+=dt; round_left=fmaxf(0,ROUND_SECONDS-elapsed);
    if(round_left<=0 || player_score>=TARGET_SCORE || rival_score>=TARGET_SCORE){round_over=1; SDL_SetWindowRelativeMouseMode(window,false); return;}
    fire_cooldown=fmaxf(0,fire_cooldown-dt); reload_time=fmaxf(0,reload_time-dt); invulnerable=fmaxf(0,invulnerable-dt);
    if(reload_time==0 && ammo==0) ammo=6;
    float fx=sinf(yaw), fz=-cosf(yaw), rx=cosf(yaw), rz=sinf(yaw);
    float mx=0,mz=0;
    if(settings.control_mode==0){
        const bool*keys=SDL_GetKeyboardState(NULL);
        if(keys[SDL_SCANCODE_W]){mx+=fx;mz+=fz;}
        if(keys[SDL_SCANCODE_S]){mx-=fx;mz-=fz;}
        if(keys[SDL_SCANCODE_D]){mx+=rx;mz+=rz;}
        if(keys[SDL_SCANCODE_A]){mx-=rx;mz-=rz;}
        if(keys[SDL_SCANCODE_R] && ammo<6 && reload_time<=0) reload_time=1.1f;
    } else if(gamepad){
        float lx=SDL_GetGamepadAxis(gamepad,SDL_GAMEPAD_AXIS_LEFTX)/32767.0f;
        float ly=SDL_GetGamepadAxis(gamepad,SDL_GAMEPAD_AXIS_LEFTY)/32767.0f;
        float rxaxis=SDL_GetGamepadAxis(gamepad,SDL_GAMEPAD_AXIS_RIGHTX)/32767.0f;
        float ryaxis=SDL_GetGamepadAxis(gamepad,SDL_GAMEPAD_AXIS_RIGHTY)/32767.0f;
        if(fabsf(rxaxis)>0.18f) yaw += rxaxis*2.6f*dt*settings.sensitivity;
        if(fabsf(ryaxis)>0.18f) pitch = clampf(pitch-ryaxis*2.2f*dt*settings.sensitivity,-1.2f,1.2f);
        mx += rx*lx - fx*ly; mz += rz*lx - fz*ly;
        if(SDL_GetGamepadButton(gamepad,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) mouse_down=1; else mouse_down=0;
    }
    float len=sqrtf(mx*mx+mz*mz); if(len>0.01f){mx/=len;mz/=len; float sp=6.2f*dt; move_circle(&player_x,&player_z,mx*sp,mz*sp,0.45f);}
    if(mouse_down && fire_cooldown<=0 && reload_time<=0 && ammo>0){
        float ox=player_x+fx*0.8f, oz=player_z+fz*0.8f;
        float vy=sinf(pitch), horiz=cosf(pitch);
        spawn_projectile(1,ox,1.55f,oz,fx*horiz*22,vy*22,fz*horiz*22);
        ammo--; fire_cooldown=0.28f; if(ammo==0) reload_time=1.1f;
    }
    for(int i=0;i<3;i++){
        Enemy*e=&enemies[i]; e->bob+=dt*6;
        float dx=player_x-e->x, dz=player_z-e->z; float dist=sqrtf(dx*dx+dz*dz); if(dist<0.01f)continue;
        float ux=dx/dist, uz=dz/dist;
        float mvx=0,mvz=0;
        if(dist>7){mvx+=ux*0.75f;mvz+=uz*0.75f;} else if(dist<4){mvx-=ux*0.65f;mvz-=uz*0.65f;}
        mvx += -uz*e->strafe*0.42f; mvz += ux*e->strafe*0.42f;
        float ml=sqrtf(mvx*mvx+mvz*mvz); if(ml>0.01f) move_circle(&e->x,&e->z,mvx/ml*2.2f*dt,mvz/ml*2.2f*dt,0.55f);
        e->fire-=dt;
        if(e->fire<=0 && dist<28){
            float spread=(rand()/(float)RAND_MAX-0.5f)*0.08f;
            float ca=cosf(spread),sa=sinf(spread);
            spawn_projectile(0,e->x+ux*0.8f,1.25f,e->z+uz*0.8f,(ux*ca-uz*sa)*10,0,(ux*sa+uz*ca)*10);
            e->fire=1.6f+(rand()/(float)RAND_MAX)*0.9f;
        }
    }
    update_projectiles(dt);
}

int main(void) {
    load_settings(); reset_round(); game_started=0;
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD)){SDL_Log("SDL init failed: %s",SDL_GetError());return 1;}
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,settings.quality==2?1:0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,settings.quality==2?4:settings.quality==1?2:0);
    window=SDL_CreateWindow("Shellstrike: Frost Arena",WINDOW_WIDTH,WINDOW_HEIGHT,SDL_WINDOW_OPENGL|(settings.fullscreen?SDL_WINDOW_FULLSCREEN:0));
    if(!window){SDL_Log("%s",SDL_GetError());SDL_Quit();return 1;}
    SDL_GLContext gl=SDL_GL_CreateContext(window);
    if(!gl){SDL_Log("%s",SDL_GetError());SDL_DestroyWindow(window);SDL_Quit();return 1;}
    glEnable(GL_TEXTURE_2D); make_texture(&ice_texture,0); make_texture(&wall_texture,1);
    apply_settings_to_window();
    Uint64 last=SDL_GetPerformanceCounter(); int running=1;
    while(running){
        Uint64 now=SDL_GetPerformanceCounter(); float dt=(float)((double)(now-last)/SDL_GetPerformanceFrequency()); last=now; if(dt>0.05f)dt=0.05f;
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_EVENT_QUIT) running=0;
            else if(event.type==SDL_EVENT_GAMEPAD_ADDED){gamepad=SDL_OpenGamepad(event.gdevice.which); SDL_Log("Gamepad connected");}
            else if(event.type==SDL_EVENT_GAMEPAD_REMOVED && gamepad){SDL_CloseGamepad(gamepad);gamepad=NULL;}
            else if(event.type==SDL_EVENT_KEY_DOWN){
                SDL_Keycode key=event.key.key;
                if(in_menu){
                    if(key==SDLK_UP) menu_item=(menu_item+7)%8;
                    else if(key==SDLK_DOWN) menu_item=(menu_item+1)%8;
                    else if(key==SDLK_LEFT) adjust_menu(-1);
                    else if(key==SDLK_RIGHT) adjust_menu(1);
                    else if(key==SDLK_RETURN||key==SDLK_KP_ENTER){ if(menu_item==6) start_game(); else if(menu_item==7) running=0; else adjust_menu(1); }
                    else if(key==SDLK_BACKSPACE && menu_item==0){size_t n=strlen(settings.player_name); if(n)settings.player_name[n-1]='\0'; save_settings();}
                } else if(key==SDLK_ESCAPE){in_menu=1; SDL_SetWindowRelativeMouseMode(window,false); save_settings();}
                else if(key==SDLK_R && ammo<6 && reload_time<=0) reload_time=1.1f;
            }
            else if(event.type==SDL_EVENT_TEXT_INPUT && in_menu && menu_item==0){
                const char*s=event.text.text; size_t n=strlen(settings.player_name);
                for(int i=0;s[i] && n<sizeof(settings.player_name)-1;i++){unsigned char c=(unsigned char)s[i]; if(isalnum(c)||c=='_'||c=='-')settings.player_name[n++]=c;} settings.player_name[n]='\0'; save_settings();
            }
            else if(event.type==SDL_EVENT_MOUSE_MOTION && !in_menu && settings.control_mode==0){
                yaw += event.motion.xrel*0.0022f*settings.sensitivity;
                pitch=clampf(pitch-event.motion.yrel*0.0018f*settings.sensitivity,-1.2f,1.2f);
            }
            else if(event.type==SDL_EVENT_MOUSE_BUTTON_DOWN && !in_menu){mouse_down=event.button.button==SDL_BUTTON_LEFT; if(settings.control_mode==0)SDL_SetWindowRelativeMouseMode(window,true);}
            else if(event.type==SDL_EVENT_MOUSE_BUTTON_UP && event.button.button==SDL_BUTTON_LEFT) mouse_down=0;
            else if(event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN && in_menu){
                if(event.gbutton.button==SDL_GAMEPAD_BUTTON_DPAD_UP) menu_item=(menu_item+7)%8;
                else if(event.gbutton.button==SDL_GAMEPAD_BUTTON_DPAD_DOWN) menu_item=(menu_item+1)%8;
                else if(event.gbutton.button==SDL_GAMEPAD_BUTTON_DPAD_LEFT) adjust_menu(-1);
                else if(event.gbutton.button==SDL_GAMEPAD_BUTTON_DPAD_RIGHT) adjust_menu(1);
                else if(event.gbutton.button==SDL_GAMEPAD_BUTTON_SOUTH){ if(menu_item==6)start_game(); else if(menu_item==7)running=0; else adjust_menu(1); }
            }
            else if(event.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN && !in_menu && event.gbutton.button==SDL_GAMEPAD_BUTTON_START){in_menu=1;SDL_SetWindowRelativeMouseMode(window,false);}
        }
        if(!in_menu) update_game(dt);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        if(in_menu) draw_menu(); else draw_game();
        SDL_GL_SwapWindow(window);
    }
    save_settings();
    if(gamepad)SDL_CloseGamepad(gamepad);
    if(ice_texture)glDeleteTextures(1,&ice_texture); if(wall_texture)glDeleteTextures(1,&wall_texture);
    SDL_GL_DestroyContext(gl); SDL_DestroyWindow(window); SDL_Quit(); return 0;
}
