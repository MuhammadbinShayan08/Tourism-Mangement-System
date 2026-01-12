#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

/* ==========================================
   CONSTANTS & DEFINES
   ========================================== */
#define MAX_PACKAGES 200
#define MAX_USERS 100
#define SCREEN_WIDTH 1024
#define SCREEN_HEIGHT 768
#define MAX_INPUT_CHARS 128

// Colors
#define THEME_COLOR (Color){ 0, 121, 241, 255 }      // Raylib Blue
#define THEME_BG    (Color){ 240, 240, 240, 255 }    // Light Gray
#define THEME_DARK  (Color){ 0, 82, 172, 255 }       // Darker Blue

/* ==========================================
   DATA STRUCTURES (Identical to original)
   ========================================== */
struct Package {
    int id;
    char category[64];
    char name[128];
    char route[512];
    char duration[64];
    float price;
    char season[64];
    char highlights[512];
    char description[1024];
    float rating;
};

struct Booking {
    int bookingId;
    char customerName[128];
    char packageName[128];
    char phone[20];
    char cnic[20];
    int hotelStars;
    char roomType[32];
    char transport[64];
    char mealPlan[64];
    char addons[256];
    float totalCost;
    char dateTime[64];
};

struct User {
    char username[64];
    char password[64];
    char fullName[128];
    char email[128];
    char city[64];
    char region[64];
    char country[64];
    double latitude;
    double longitude;
    int isAdmin;
};

/* ==========================================
   STATE MANAGEMENT
   ========================================== */
typedef enum {
    STATE_LOGIN,
    STATE_REGISTER,
    STATE_DASHBOARD_USER,
    STATE_DASHBOARD_ADMIN,
    STATE_VIEW_PACKAGES,
    STATE_PACKAGE_DETAILS,
    STATE_BOOKING_FORM,
    STATE_VIEW_BOOKINGS,
    STATE_ADD_PACKAGE,
    STATE_DELETE_PACKAGE, // Admin only
    STATE_DELETE_USER     // Admin only
} AppState;

// Global Data
struct Package packages[MAX_PACKAGES];
struct User users[MAX_USERS];
int totalPackages = 0;
int totalUsers = 0;

// Session Data
struct User currentUser;
int isLoggedIn = 0;
char statusMessage[256] = "";
float statusTimer = 0.0f;

// UI State Variables
AppState currentState = STATE_LOGIN;
Vector2 scrollPosition = { 0, 0 };
int selectedPackageIndex = -1;

// Input Buffer Struct for simplified text box handling
typedef struct {
    char text[MAX_INPUT_CHARS];
    bool active;
} InputField;

// Input Fields for Login/Reg
InputField inpUser, inpPass, inpName, inpEmail;
// Input Fields for Booking
InputField inpPhone, inpCNIC;
// Input Fields for Add Package
InputField inpPkgId, inpPkgCat, inpPkgName, inpPkgRoute, inpPkgDur, inpPkgPrice, inpPkgSeason, inpPkgHigh, inpPkgDesc, inpPkgRate;
// Input for Search
InputField inpSearch;
// Input for Admin Actions
InputField inpDeleteTarget;

// Booking Temporary State
int bookHotelStars = 3;
int bookRoomIdx = 0;
int bookTransIdx = 0;
int bookMealIdx = 0;
bool bookAddonDrone = false;
bool bookAddonJeep = false;
bool bookAddonRaft = false;
bool bookAddonTrek = false;
bool bookAddonPickup = false;

/* ==========================================
   FORWARD DECLARATIONS
   ========================================== */
void LoadData();
void DetectLocation(char *city, char *region, char *country, double *lat, double *lon);
int LoadUsers();
int LoadPackages();
void SaveUser(struct User *u);
void SaveBooking(struct Booking *b);
void SavePackageFile();
void DeletePackageLogic(int id);
void DeleteUserLogic(char* username);
int IsNumeric(char *str);

/* ==========================================
   HELPER FUNCTIONS (Logic)
   ========================================== */
int TextContains(const char *text, const char *search) {
    if (!text || !search) return 0;
    // Simple case-insensitive substring
    char tCopy[1024], sCopy[128];
    strncpy(tCopy, text, 1023); tCopy[1023] = '\0';
    strncpy(sCopy, search, 127); sCopy[127] = '\0';
    for(int i=0; tCopy[i]; i++) tCopy[i] = tolower(tCopy[i]);
    for(int i=0; sCopy[i]; i++) sCopy[i] = tolower(sCopy[i]);
    return strstr(tCopy, sCopy) != NULL;
}

void SetStatus(const char* msg) {
    strncpy(statusMessage, msg, 255);
    statusTimer = 3.0f; // Show for 3 seconds
}

/* ==========================================
   GUI COMPONENTS
   ========================================== */
// Handles keyboard input for the active text field
void HandleTextInput(InputField *field, bool passwordMode, bool numericOnly) {
    if (!field->active) return;

    int key = GetCharPressed();
    while (key > 0) {
        if ((key >= 32) && (key <= 125) && (strlen(field->text) < MAX_INPUT_CHARS - 1)) {
            if (!numericOnly || (key >= '0' && key <= '9')) {
                int len = strlen(field->text);
                field->text[len] = (char)key;
                field->text[len + 1] = '\0';
            }
        }
        key = GetCharPressed();
    }

    if (IsKeyPressed(KEY_BACKSPACE)) {
        int len = strlen(field->text);
        if (len > 0) field->text[len - 1] = '\0';
    }
}

// Draw a Button. Returns true if clicked.
bool GuiButton(Rectangle bounds, const char* text) {
    Vector2 mousePoint = GetMousePosition();
    bool isHover = CheckCollisionPointRec(mousePoint, bounds);
    
    Color col = isHover ? THEME_DARK : THEME_COLOR;
    DrawRectangleRec(bounds, col);
    DrawRectangleLinesEx(bounds, 2, DARKGRAY);
    
    int textWidth = MeasureText(text, 20);
    DrawText(text, bounds.x + (bounds.width - textWidth)/2, bounds.y + (bounds.height - 20)/2, 20, WHITE);
    
    if (isHover && IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) return true;
    return false;
}

// Draw a Text Input Box
void GuiTextBox(Rectangle bounds, InputField *field, const char* placeholder, bool isPassword) {
    Vector2 mousePoint = GetMousePosition();
    bool isHover = CheckCollisionPointRec(mousePoint, bounds);
    
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        field->active = isHover;
    }

    DrawRectangleRec(bounds, WHITE);
    DrawRectangleLinesEx(bounds, field->active ? 2 : 1, field->active ? THEME_COLOR : GRAY);
    
    const char* display = field->text;
    char passBuffer[128];
    if (isPassword) {
        memset(passBuffer, '*', strlen(field->text));
        passBuffer[strlen(field->text)] = '\0';
        display = passBuffer;
    }

    if (strlen(display) == 0 && !field->active) {
        DrawText(placeholder, bounds.x + 5, bounds.y + 8, 20, LIGHTGRAY);
    } else {
        DrawText(display, bounds.x + 5, bounds.y + 8, 20, BLACK);
    }
    
    // Blinking cursor
    if (field->active && ((int)(GetTime() * 2) % 2) == 0) {
        int width = MeasureText(display, 20);
        DrawRectangle(bounds.x + 8 + width, bounds.y + 5, 2, 20, BLACK);
    }
}

// Draw a toggle button (for booleans)
bool GuiToggle(Rectangle bounds, const char* text, bool active) {
    Vector2 mousePoint = GetMousePosition();
    bool isHover = CheckCollisionPointRec(mousePoint, bounds);
    
    DrawRectangleRec(bounds, active ? THEME_COLOR : LIGHTGRAY);
    DrawRectangleLinesEx(bounds, 1, GRAY);
    
    DrawText(text, bounds.x + 10, bounds.y + 5, 20, active ? WHITE : DARKGRAY);
    
    if (isHover && IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) return !active;
    return active;
}

// Draw a Scroll Bar with draggable thumb
bool GuiScrollBar(Rectangle bounds, float *scrollPos, float contentHeight, float viewHeight) {
    if (contentHeight <= viewHeight) return false; // No scrollbar needed
    
    float thumbHeight = (viewHeight / contentHeight) * bounds.height;
    if (thumbHeight < 20) thumbHeight = 20; // Minimum thumb size
    
    float maxScroll = contentHeight - viewHeight;
    float thumbY = (*scrollPos / maxScroll) * (bounds.height - thumbHeight);
    
    Rectangle thumbRect = {bounds.x, bounds.y + thumbY, bounds.width, thumbHeight};
    
    // Draw track
    DrawRectangleRec(bounds, LIGHTGRAY);
    DrawRectangleLinesEx(bounds, 1, DARKGRAY);
    
    // Draw thumb
    Color thumbColor = CheckCollisionPointRec(GetMousePosition(), thumbRect) ? THEME_DARK : GRAY;
    DrawRectangleRec(thumbRect, thumbColor);
    DrawRectangleLinesEx(thumbRect, 1, DARKGRAY);
    
    // Handle dragging
    static bool dragging = false;
    static float dragOffset = 0;
    
    Vector2 mouse = GetMousePosition();
    if (CheckCollisionPointRec(mouse, thumbRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        dragging = true;
        dragOffset = mouse.y - thumbRect.y;
    }
    
    if (dragging) {
        if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
            dragging = false;
        } else {
            float newY = mouse.y - dragOffset;
            newY = (newY < bounds.y) ? bounds.y : ((newY > bounds.y + bounds.height - thumbHeight) ? bounds.y + bounds.height - thumbHeight : newY);
            *scrollPos = ((newY - bounds.y) / (bounds.height - thumbHeight)) * maxScroll;
        }
    }
    
    return true;
}

/* ==========================================
   SCREENS
   ========================================== */

void DrawHeader() {
    DrawRectangle(0, 0, SCREEN_WIDTH, 60, THEME_COLOR);
    DrawText("TOURISM MANAGEMENT SYSTEM", 20, 15, 30, WHITE);
    
    if (isLoggedIn) {
        char buf[200];
        snprintf(buf, 200, "User: %s | %s", currentUser.username, currentUser.city);
        int w = MeasureText(buf, 20);
        DrawText(buf, SCREEN_WIDTH - w - 20, 20, 20, WHITE);
    }
}

void DrawStatusMessage() {
    if (statusTimer > 0) {
        DrawRectangle(0, SCREEN_HEIGHT - 40, SCREEN_WIDTH, 40, ORANGE);
        DrawText(statusMessage, 20, SCREEN_HEIGHT - 30, 20, WHITE);
        statusTimer -= GetFrameTime();
    }
}

// --- LOGIN SCREEN ---
void UpdateDrawLogin() {
    DrawText("LOGIN", SCREEN_WIDTH/2 - 60, 150, 40, THEME_DARK);
    
    HandleTextInput(&inpUser, false, false);
    HandleTextInput(&inpPass, true, false);
    
    GuiTextBox((Rectangle){SCREEN_WIDTH/2 - 150, 220, 300, 40}, &inpUser, "Username", false);
    GuiTextBox((Rectangle){SCREEN_WIDTH/2 - 150, 280, 300, 40}, &inpPass, "Password", true);
    
    if (GuiButton((Rectangle){SCREEN_WIDTH/2 - 150, 350, 140, 40}, "Login")) {
        // Logic
        LoadData();
        int found = 0;
        for(int i=0; i<totalUsers; i++) {
            if(strcmp(users[i].username, inpUser.text)==0 && strcmp(users[i].password, inpPass.text)==0) {
                currentUser = users[i];
                isLoggedIn = 1;
                found = 1;
                SetStatus("Login Successful!");
                if(currentUser.isAdmin) currentState = STATE_DASHBOARD_ADMIN;
                else currentState = STATE_DASHBOARD_USER;
                break;
            }
        }
        if(!found) SetStatus("Invalid Credentials!");
    }
    
    if (GuiButton((Rectangle){SCREEN_WIDTH/2 + 10, 350, 140, 40}, "Register")) {
        currentState = STATE_REGISTER;
        // Clear fields
        memset(inpUser.text, 0, MAX_INPUT_CHARS);
        memset(inpPass.text, 0, MAX_INPUT_CHARS);
        memset(inpName.text, 0, MAX_INPUT_CHARS);
        memset(inpEmail.text, 0, MAX_INPUT_CHARS);
    }
}

// --- REGISTER SCREEN ---
void UpdateDrawRegister() {
    DrawText("NEW USER REGISTRATION", SCREEN_WIDTH/2 - 180, 100, 30, THEME_DARK);
    
    HandleTextInput(&inpUser, false, false);
    HandleTextInput(&inpPass, true, false);
    HandleTextInput(&inpName, false, false);
    HandleTextInput(&inpEmail, false, false);
    
    int y = 160;
    DrawText("Username:", SCREEN_WIDTH/2 - 200, y+10, 20, GRAY);
    GuiTextBox((Rectangle){SCREEN_WIDTH/2 - 50, y, 300, 40}, &inpUser, "Username", false);
    
    y += 60;
    DrawText("Password:", SCREEN_WIDTH/2 - 200, y+10, 20, GRAY);
    GuiTextBox((Rectangle){SCREEN_WIDTH/2 - 50, y, 300, 40}, &inpPass, "Password", true);
    
    y += 60;
    DrawText("Full Name:", SCREEN_WIDTH/2 - 200, y+10, 20, GRAY);
    GuiTextBox((Rectangle){SCREEN_WIDTH/2 - 50, y, 300, 40}, &inpName, "Full Name", false);
    
    y += 60;
    DrawText("Email:", SCREEN_WIDTH/2 - 200, y+10, 20, GRAY);
    GuiTextBox((Rectangle){SCREEN_WIDTH/2 - 50, y, 300, 40}, &inpEmail, "user@example.com", false);
    
    if (GuiButton((Rectangle){SCREEN_WIDTH/2 - 150, y+80, 140, 40}, "Submit")) {
        // Validation
        if(strlen(inpUser.text) < 3 || strlen(inpPass.text) < 3) {
            SetStatus("Username/Pass too short!");
        } else {
            // Check exist
            int exists = 0;
            for(int i=0; i<totalUsers; i++) if(strcmp(users[i].username, inpUser.text)==0) exists=1;
            
            if(exists) {
                SetStatus("Username already exists!");
            } else {
                SetStatus("Detecting Location (Please Wait)...");
                // Force a draw before blocking
                BeginDrawing();
                ClearBackground(THEME_BG);
                DrawHeader();
                DrawText("Detecting Location via IP...", SCREEN_WIDTH/2 - 150, SCREEN_HEIGHT/2, 20, BLACK);
                EndDrawing();

                struct User u;
                strcpy(u.username, inpUser.text);
                strcpy(u.password, inpPass.text);
                strcpy(u.fullName, inpName.text);
                strcpy(u.email, inpEmail.text);
                DetectLocation(u.city, u.region, u.country, &u.latitude, &u.longitude);
                u.isAdmin = 0;
                SaveUser(&u);
                LoadUsers(); // Refresh
                SetStatus("Registered Successfully! Please Login.");
                currentState = STATE_LOGIN;
            }
        }
    }
    
    if (GuiButton((Rectangle){SCREEN_WIDTH/2 + 10, y+80, 140, 40}, "Back")) {
        currentState = STATE_LOGIN;
    }
}

// --- DASHBOARD (User & Admin) ---
void UpdateDrawDashboard() {
    DrawText(currentUser.isAdmin ? "ADMIN DASHBOARD" : "USER DASHBOARD", 50, 100, 30, BLACK);
    
    DrawText("Your Location:", 50, 150, 20, GRAY);
    DrawText(TextFormat("%s, %s, %s", currentUser.city, currentUser.region, currentUser.country), 200, 150, 20, BLACK);
    DrawText(TextFormat("Coordinates: %.4f, %.4f", currentUser.latitude, currentUser.longitude), 200, 175, 20, BLACK);

    int startY = 250;
    
    if (!currentUser.isAdmin) {
        if (GuiButton((Rectangle){50, startY, 200, 50}, "View Packages")) {
            selectedPackageIndex = -1;
            currentState = STATE_VIEW_PACKAGES;
        }
        
        if (GuiButton((Rectangle){270, startY, 200, 50}, "My Bookings")) {
            currentState = STATE_VIEW_BOOKINGS;
        }
    }

    if (currentUser.isAdmin) {
        if (GuiButton((Rectangle){50, startY, 200, 50}, "Add Package")) {
            // Clear inputs
            memset(inpPkgId.text, 0, MAX_INPUT_CHARS);
            memset(inpPkgCat.text, 0, MAX_INPUT_CHARS);
            memset(inpPkgName.text, 0, MAX_INPUT_CHARS);
            memset(inpPkgPrice.text, 0, MAX_INPUT_CHARS);
            currentState = STATE_ADD_PACKAGE;
        }
        if (GuiButton((Rectangle){270, startY, 200, 50}, "Delete Package")) {
            memset(inpDeleteTarget.text, 0, MAX_INPUT_CHARS);
            currentState = STATE_DELETE_PACKAGE;
        }
        if (GuiButton((Rectangle){490, startY, 200, 50}, "Delete User")) {
            memset(inpDeleteTarget.text, 0, MAX_INPUT_CHARS);
            currentState = STATE_DELETE_USER;
        }
    }
    
    if (GuiButton((Rectangle){50, SCREEN_HEIGHT - 80, 150, 40}, "Logout")) {
        isLoggedIn = 0;
        currentState = STATE_LOGIN;
        memset(inpUser.text, 0, MAX_INPUT_CHARS);
        memset(inpPass.text, 0, MAX_INPUT_CHARS);
    }
    
    if (!currentUser.isAdmin) {
        // Recommendations
        DrawRectangle(50, 400, SCREEN_WIDTH - 100, 200, WHITE);
        DrawRectangleLines(50, 400, SCREEN_WIDTH - 100, 200, GRAY);
        DrawText("Recommended For You (Location Based)", 70, 410, 20, THEME_DARK);
        
        // Simple logic to show a recommendation
        int recIdx = -1;
        for(int i=0; i<totalPackages; i++) {
            if(TextContains(packages[i].route, currentUser.city) || TextContains(packages[i].route, currentUser.country)) {
                recIdx = i;
                break;
            }
        }
        if (recIdx == -1 && totalPackages > 0) recIdx = rand() % totalPackages;
        
        if (recIdx != -1) {
            DrawText(packages[recIdx].name, 70, 450, 24, BLACK);
            DrawText(packages[recIdx].category, 70, 480, 20, GRAY);
            DrawText(TextFormat("Price: Rs %.2f | Rating: %.1f", packages[recIdx].price, packages[recIdx].rating), 70, 510, 20, THEME_COLOR);
            if (GuiButton((Rectangle){SCREEN_WIDTH - 250, 540, 130, 40}, "View Details")) {
                selectedPackageIndex = recIdx;
                currentState = STATE_PACKAGE_DETAILS;
            }
        } else {
            DrawText("No packages available.", 70, 450, 20, GRAY);
        }
    }
}

// --- PACKAGE LIST ---
void UpdateDrawPackageList() {
    if (GuiButton((Rectangle){20, 80, 100, 40}, "Back")) {
        currentState = currentUser.isAdmin ? STATE_DASHBOARD_ADMIN : STATE_DASHBOARD_USER;
    }
    
    DrawText("AVAILABLE PACKAGES", 150, 85, 30, BLACK);
    
    // Search Box
    HandleTextInput(&inpSearch, false, false);
    GuiTextBox((Rectangle){50, 120, 300, 40}, &inpSearch, "Search packages...", false);
    
    // List Area
    Rectangle listRect = {50, 170, SCREEN_WIDTH - 120, SCREEN_HEIGHT - 190};
    DrawRectangleRec(listRect, WHITE);
    DrawRectangleLinesEx(listRect, 1, GRAY);
    
    // Scroll Bar
    Rectangle scrollBarRect = {listRect.x + listRect.width, listRect.y, 20, listRect.height};
    
    BeginScissorMode((int)listRect.x, (int)listRect.y, (int)listRect.width, (int)listRect.height);
    
    float itemHeight = 100;
    float y = listRect.y + 10 - scrollPosition.y;
    
    for(int i=0; i<totalPackages; i++) {
        if (strlen(inpSearch.text) > 0 && 
            !TextContains(packages[i].name, inpSearch.text) && 
            !TextContains(packages[i].category, inpSearch.text) && 
            !TextContains(packages[i].route, inpSearch.text)) continue;
        
        Rectangle itemRect = {listRect.x + 10, y, listRect.width - 40, itemHeight};
        
        // Only draw if visible
        if (y + itemHeight > listRect.y && y < listRect.y + listRect.height) {
            DrawRectangleRec(itemRect, THEME_BG);
            DrawRectangleLinesEx(itemRect, 1, LIGHTGRAY);
            
            DrawText(packages[i].name, itemRect.x + 10, itemRect.y + 10, 24, BLACK);
            DrawText(TextFormat("%s | %s", packages[i].category, packages[i].duration), itemRect.x + 10, itemRect.y + 40, 20, GRAY);
            DrawText(TextFormat("Rs %.2f", packages[i].price), itemRect.x + itemRect.width - 150, itemRect.y + 10, 24, THEME_COLOR);
            DrawText(TextFormat("Rating: %.1f", packages[i].rating), itemRect.x + itemRect.width - 150, itemRect.y + 40, 20, DARKGRAY);
            
            if (GuiButton((Rectangle){itemRect.x + itemRect.width - 120, itemRect.y + 60, 100, 30}, "Details")) {
                selectedPackageIndex = i;
                currentState = STATE_PACKAGE_DETAILS;
            }
        }
        y += itemHeight + 10;
    }
    
    EndScissorMode();
    
    // Scroll Logic
    float contentHeight = totalPackages * (itemHeight + 10); // Approximation, since filtered
    scrollPosition.y -= GetMouseWheelMove() * 20;
    if (scrollPosition.y < 0) scrollPosition.y = 0;
    if (scrollPosition.y > contentHeight - listRect.height) scrollPosition.y = contentHeight - listRect.height;
    if (contentHeight < listRect.height) scrollPosition.y = 0;
    
    // Draw Scroll Bar
    GuiScrollBar(scrollBarRect, &scrollPosition.y, contentHeight, listRect.height);
}

// --- PACKAGE DETAILS ---
void UpdateDrawPackageDetails() {
    if (selectedPackageIndex == -1) { currentState = STATE_VIEW_PACKAGES; return; }
    struct Package *p = &packages[selectedPackageIndex];
    
    if (GuiButton((Rectangle){20, 80, 100, 40}, "Back")) currentState = STATE_VIEW_PACKAGES;
    
    int startY = 140;
    int x = 50;
    
    DrawText(p->name, x, startY, 40, THEME_DARK);
    DrawText(TextFormat("(%s)", p->category), x, startY + 50, 24, GRAY);
    
    DrawText("Route:", x, startY + 100, 20, BLACK);
    DrawText(p->route, x + 100, startY + 100, 20, DARKGRAY);
    
    DrawText("Duration:", x, startY + 130, 20, BLACK);
    DrawText(p->duration, x + 100, startY + 130, 20, DARKGRAY);
    
    DrawText("Season:", x, startY + 160, 20, BLACK);
    DrawText(p->season, x + 100, startY + 160, 20, DARKGRAY);
    
    DrawText("Highlights:", x, startY + 200, 20, BLACK);
    DrawText(p->highlights, x, startY + 230, 18, DARKGRAY); // Wrap manually or just cut off in simple gui
    
    DrawText("Description:", x, startY + 270, 20, BLACK);
    DrawText(p->description, x, startY + 300, 18, DARKGRAY);
    
    DrawText(TextFormat("PRICE: Rs %.2f", p->price), x, startY + 380, 30, THEME_COLOR);
    
    if (GuiButton((Rectangle){x, startY + 440, 200, 50}, "BOOK NOW")) {
        // Init Booking Form Defaults
        memset(inpPhone.text, 0, MAX_INPUT_CHARS);
        memset(inpCNIC.text, 0, MAX_INPUT_CHARS);
        bookHotelStars = 3;
        bookRoomIdx = 0;
        bookTransIdx = 0;
        bookMealIdx = 0;
        bookAddonDrone = bookAddonJeep = bookAddonRaft = bookAddonTrek = bookAddonPickup = false;
        currentState = STATE_BOOKING_FORM;
    }
}

// --- BOOKING FORM ---
void UpdateDrawBookingForm() {
    struct Package *p = &packages[selectedPackageIndex];
    
    DrawText("BOOKING FORM", 50, 80, 30, BLACK);
    DrawText(TextFormat("Package: %s", p->name), 50, 120, 20, GRAY);
    
    HandleTextInput(&inpPhone, false, true);
    HandleTextInput(&inpCNIC, false, true);
    
    int col1 = 50;
    int col2 = 500;
    int y = 160;
    
    GuiTextBox((Rectangle){col1, y, 300, 40}, &inpPhone, "Phone (11 Digits)", false);
    GuiTextBox((Rectangle){col2, y, 300, 40}, &inpCNIC, "CNIC (13 Digits)", false);
    
    y += 60;
    DrawText("Hotel Class:", col1, y, 20, BLACK);
    if(GuiButton((Rectangle){col1 + 120, y-5, 200, 30}, TextFormat("%d-Star Hotel", bookHotelStars))) {
        bookHotelStars++; if(bookHotelStars > 5) bookHotelStars = 3;
    }
    
    char* rooms[] = {"Single", "Double", "Family"};
    DrawText("Room Type:", col2, y, 20, BLACK);
    if(GuiButton((Rectangle){col2 + 120, y-5, 200, 30}, rooms[bookRoomIdx])) {
        bookRoomIdx = (bookRoomIdx + 1) % 3;
    }
    
    y += 50;
    char* trans[] = {"Bus", "Car", "Flight", "Train"};
    DrawText("Transport:", col1, y, 20, BLACK);
    if(GuiButton((Rectangle){col1 + 120, y-5, 200, 30}, trans[bookTransIdx])) {
        bookTransIdx = (bookTransIdx + 1) % 4;
    }
    
    char* meals[] = {"Only Breakfast", "Full Board", "None"};
    DrawText("Meal Plan:", col2, y, 20, BLACK);
    if(GuiButton((Rectangle){col2 + 120, y-5, 200, 30}, meals[bookMealIdx])) {
        bookMealIdx = (bookMealIdx + 1) % 3;
    }
    
    y += 50;
    DrawText("Add-ons:", col1, y, 20, BLACK);
    y += 30;
    bookAddonDrone = GuiToggle((Rectangle){col1, y, 200, 30}, "Drone (Rs 8000)", bookAddonDrone);
    bookAddonJeep = GuiToggle((Rectangle){col1+220, y, 200, 30}, "Jeep (Rs 4000)", bookAddonJeep);
    bookAddonRaft = GuiToggle((Rectangle){col1+440, y, 200, 30}, "Rafting (Rs 3500)", bookAddonRaft);
    y += 40;
    bookAddonTrek = GuiToggle((Rectangle){col1, y, 200, 30}, "Trekking (Rs 6000)", bookAddonTrek);
    bookAddonPickup = GuiToggle((Rectangle){col1+220, y, 200, 30}, "Pickup (Rs 3000)", bookAddonPickup);
    
    // Calculate Live Cost
    float total = p->price;
    if(bookHotelStars == 4) total += p->price * 0.25f;
    if(bookHotelStars == 5) total += p->price * 0.60f;
    if(bookRoomIdx == 0) total += 2000;
    if(bookRoomIdx == 2) total -= 1000;
    if(bookAddonDrone) total += 8000;
    if(bookAddonJeep) total += 4000;
    if(bookAddonRaft) total += 3500;
    if(bookAddonTrek) total += 6000;
    if(bookAddonPickup) total += 3000;
    total *= 1.05f; // Tax
    
    DrawRectangle(0, SCREEN_HEIGHT - 120, SCREEN_WIDTH, 120, LIGHTGRAY);
    DrawText(TextFormat("Total Cost (inc. Tax): Rs %.2f", total), 50, SCREEN_HEIGHT - 100, 30, THEME_DARK);
    
    if (GuiButton((Rectangle){50, SCREEN_HEIGHT - 60, 200, 40}, "CONFIRM BOOKING")) {
        if(strlen(inpPhone.text) != 11) SetStatus("Phone must be 11 digits!");
        else if(strlen(inpCNIC.text) != 13) SetStatus("CNIC must be 13 digits!");
        else {
            struct Booking b;
            b.bookingId = rand() % 90000 + 10000;
            strcpy(b.customerName, currentUser.username);
            strcpy(b.packageName, p->name);
            strcpy(b.phone, inpPhone.text);
            strcpy(b.cnic, inpCNIC.text);
            b.hotelStars = bookHotelStars;
            strcpy(b.roomType, rooms[bookRoomIdx]);
            strcpy(b.transport, trans[bookTransIdx]);
            strcpy(b.mealPlan, meals[bookMealIdx]);
            b.totalCost = total;
            
            // Build addon string
            strcpy(b.addons, "");
            if(bookAddonDrone) strcat(b.addons, "Drone, ");
            if(bookAddonJeep) strcat(b.addons, "Jeep, ");
            if(bookAddonRaft) strcat(b.addons, "Rafting, ");
            if(bookAddonTrek) strcat(b.addons, "Trekking, ");
            if(bookAddonPickup) strcat(b.addons, "Pickup");
            
            time_t now = time(0);
            strftime(b.dateTime, 64, "%Y-%m-%d %H:%M", localtime(&now));
            
            SaveBooking(&b);
            SetStatus("Booking Confirmed!");
            currentState = STATE_VIEW_BOOKINGS;
        }
    }
    
    if (GuiButton((Rectangle){270, SCREEN_HEIGHT - 60, 100, 40}, "Cancel")) {
        currentState = STATE_PACKAGE_DETAILS;
    }
}

// --- BOOKINGS LIST ---
void UpdateDrawBookings() {
    if (GuiButton((Rectangle){20, 80, 100, 40}, "Back")) {
        currentState = currentUser.isAdmin ? STATE_DASHBOARD_ADMIN : STATE_DASHBOARD_USER;
    }
    
    DrawText("BOOKING HISTORY", 150, 85, 30, BLACK);
    
    Rectangle listRect = {50, 140, SCREEN_WIDTH - 120, SCREEN_HEIGHT - 160};
    DrawRectangleRec(listRect, WHITE);
    DrawRectangleLinesEx(listRect, 1, GRAY);
    
    // Scroll Bar
    Rectangle scrollBarRect = {listRect.x + listRect.width, listRect.y, 20, listRect.height};
    
    BeginScissorMode((int)listRect.x, (int)listRect.y, (int)listRect.width, (int)listRect.height);
    
    FILE *file = fopen("bookings.txt", "r");
    float y = listRect.y + 10 - scrollPosition.y;
    int count = 0;
    
    if (file) {
        char line[1024];
        char bookingId[20] = "";
        char customer[128] = "";
        char package[128] = "";
        char hotel[64] = "";
        char room[32] = "";
        char transport[64] = "";
        char meal[64] = "";
        char addons[256] = "";
        char total[32] = "";
        char date[64] = "";
        char phone[20] = "";
        char cnic[20] = "";
        
        while(fgets(line, 1024, file)) {
            // Remove newline
            size_t len = strlen(line);
            if (len > 0 && line[len-1] == '\n') line[len-1] = '\0';
            
            if(strstr(line, "BookingID:")) {
                // Parse booking ID and customer
                sscanf(line, "BookingID: %s | Customer: %s | Package: %[^\n]", bookingId, customer, package);
                // Remove trailing spaces
                char *ptr = package + strlen(package) - 1;
                while(ptr > package && *ptr == ' ') *ptr-- = '\0';
            } else if(strstr(line, "Hotel:")) {
                sscanf(line, "Hotel: %[^\n]", hotel);
                // Parse room, transport, meal from hotel line
                char *ptr = strstr(hotel, " | Room: ");
                if (ptr) {
                    *ptr = '\0';
                    ptr += 9; // skip " | Room: "
                    char *end = strstr(ptr, " | Transport: ");
                    if (end) {
                        *end = '\0';
                        strcpy(room, ptr);
                        ptr = end + 14; // skip " | Transport: "
                        end = strstr(ptr, " | Meal: ");
                        if (end) {
                            *end = '\0';
                            strcpy(transport, ptr);
                            ptr = end + 9; // skip " | Meal: "
                            strcpy(meal, ptr);
                        }
                    }
                }
            } else if(strstr(line, "Add-ons:")) {
                sscanf(line, "Add-ons: %[^\n]", addons);
            } else if(strstr(line, "Total:")) {
                sscanf(line, "Total: %s | Date: %[^\n]", total, date);
            } else if(strstr(line, "Phone:")) {
                sscanf(line, "Phone: %s | CNIC: %s", phone, cnic);
            } else if(strstr(line, "-----")) {
                // If user is admin or booking belongs to user
                if (currentUser.isAdmin || strcmp(customer, currentUser.username) == 0) {
                    // Draw Block
                    if (y > listRect.y - 200 && y < listRect.y + listRect.height) {
                        DrawRectangle(listRect.x+10, y, listRect.width-40, 180, THEME_BG);
                        DrawRectangleLinesEx((Rectangle){listRect.x+10, y, listRect.width-40, 180}, 1, LIGHTGRAY);
                        
                        float textY = y + 10;
                        DrawText(TextFormat("Booking ID: %s", bookingId), listRect.x + 20, textY, 16, BLACK);
                        textY += 22;
                        DrawText(TextFormat("Package: %s", package), listRect.x + 20, textY, 16, THEME_DARK);
                        textY += 22;
                        DrawText(TextFormat("Customer: %s", customer), listRect.x + 20, textY, 16, GRAY);
                        textY += 22;
                        DrawText(TextFormat("Hotel: %s, Room: %s, Transport: %s, Meal: %s", hotel, room, transport, meal), listRect.x + 20, textY, 14, GRAY);
                        textY += 20;
                        DrawText(TextFormat("Add-ons: %s", addons), listRect.x + 20, textY, 16, GRAY);
                        textY += 22;
                        DrawText(TextFormat("Total: %s, Date: %s", total, date), listRect.x + 20, textY, 16, THEME_COLOR);
                        textY += 22;
                        DrawText(TextFormat("Phone: %s, CNIC: %s", phone, cnic), listRect.x + 20, textY, 14, DARKGRAY);
                    }
                    y += 190;
                    count++;
                }
                // Reset for next booking
                bookingId[0] = '\0';
                customer[0] = '\0';
                package[0] = '\0';
                hotel[0] = '\0';
                room[0] = '\0';
                transport[0] = '\0';
                meal[0] = '\0';
                addons[0] = '\0';
                total[0] = '\0';
                date[0] = '\0';
                phone[0] = '\0';
                cnic[0] = '\0';
            }
        }
        fclose(file);
    }
    
    EndScissorMode();
    
    float contentHeight = count * 190;
    scrollPosition.y -= GetMouseWheelMove() * 20;
    if (scrollPosition.y < 0) scrollPosition.y = 0;
    if (scrollPosition.y > contentHeight - listRect.height) scrollPosition.y = contentHeight - listRect.height;
    
    // Draw Scroll Bar
    GuiScrollBar(scrollBarRect, &scrollPosition.y, contentHeight, listRect.height);
}

// --- ADD PACKAGE (ADMIN) ---
void UpdateDrawAddPackage() {
    DrawText("ADD NEW PACKAGE", 50, 80, 30, THEME_DARK);
    
    HandleTextInput(&inpPkgId, false, true);
    HandleTextInput(&inpPkgName, false, false);
    HandleTextInput(&inpPkgCat, false, false);
    HandleTextInput(&inpPkgPrice, false, true);
    
    int y = 140;
    GuiTextBox((Rectangle){50, y, 200, 40}, &inpPkgId, "ID (Int)", false);
    GuiTextBox((Rectangle){270, y, 400, 40}, &inpPkgName, "Name", false);
    y += 50;
    GuiTextBox((Rectangle){50, y, 300, 40}, &inpPkgCat, "Category", false);
    GuiTextBox((Rectangle){370, y, 200, 40}, &inpPkgPrice, "Price", false);
    
    // Simplification: We only implementing essential fields for the GUI demo to fit on screen
    // In a full app, you'd add scrollbars for inputs or pages
    DrawText("Note: Simpler interface for GUI. Only Key fields.", 50, y+60, 20, GRAY);
    
    if(GuiButton((Rectangle){50, y+100, 150, 40}, "Save")) {
        if(strlen(inpPkgId.text)==0 || strlen(inpPkgName.text)==0) {
            SetStatus("ID and Name required!");
        } else {
            FILE *f = fopen("packages.txt", "a");
            if(f) {
                // Defaulting some values for the quick add
                fprintf(f, "%s|%s|%s|Unknown Route|3 Days|%s|All Year|Highlights|Description|4.0\n",
                    inpPkgId.text, inpPkgCat.text, inpPkgName.text, inpPkgPrice.text);
                fclose(f);
                LoadPackages();
                SetStatus("Package Added!");
                currentState = STATE_DASHBOARD_ADMIN;
            }
        }
    }
    
    if(GuiButton((Rectangle){220, y+100, 150, 40}, "Cancel")) {
        currentState = STATE_DASHBOARD_ADMIN;
    }
}

// --- DELETE OPS (ADMIN) ---
void UpdateDrawDeleteOp() {
    DrawText(currentState == STATE_DELETE_PACKAGE ? "DELETE PACKAGE" : "DELETE USER", 50, 100, 30, RED);
    HandleTextInput(&inpDeleteTarget, false, currentState == STATE_DELETE_PACKAGE); // Numeric if pkg
    
    GuiTextBox((Rectangle){50, 150, 300, 40}, &inpDeleteTarget, currentState == STATE_DELETE_PACKAGE ? "Enter ID" : "Enter Username", false);
    
    if(GuiButton((Rectangle){50, 210, 150, 40}, "DELETE")) {
        if(currentState == STATE_DELETE_PACKAGE) {
            DeletePackageLogic(atoi(inpDeleteTarget.text));
        } else {
            if(strcmp(inpDeleteTarget.text, "Admin")==0) SetStatus("Cannot delete Main Admin!");
            else DeleteUserLogic(inpDeleteTarget.text);
        }
        currentState = STATE_DASHBOARD_ADMIN;
    }
    if(GuiButton((Rectangle){220, 210, 150, 40}, "Cancel")) {
        currentState = STATE_DASHBOARD_ADMIN;
    }
}

/* ==========================================
   FILE I/O LOGIC
   ========================================== */
void LoadData() {
    LoadUsers();
    LoadPackages();
}

int LoadUsers() {
    FILE *file = fopen("users.txt", "r");
    if (!file) {
        // Create default admin
        file = fopen("users.txt", "w");
        if(file) {
            fprintf(file, "Admin|admin1234|Administrator|admin@tourism.com|Karachi|Sindh|Pakistan|24.8607|67.0011|1\n");
            fclose(file);
        }
        file = fopen("users.txt", "r");
    }
    
    totalUsers = 0;
    char line[512];
    while(fgets(line, 512, file) && totalUsers < MAX_USERS) {
        char *parts[10];
        char *tok = strtok(line, "|");
        int c = 0;
        while(tok && c < 10) { parts[c++] = tok; tok = strtok(NULL, "|"); }
        
        if(c >= 9) { // Basic validation
            strcpy(users[totalUsers].username, parts[0]);
            strcpy(users[totalUsers].password, parts[1]);
            strcpy(users[totalUsers].fullName, parts[2]);
            strcpy(users[totalUsers].email, parts[3]);
            strcpy(users[totalUsers].city, parts[4]);
            strcpy(users[totalUsers].region, parts[5]);
            strcpy(users[totalUsers].country, parts[6]);
            users[totalUsers].latitude = atof(parts[7]);
            users[totalUsers].longitude = atof(parts[8]);
            users[totalUsers].isAdmin = atoi(parts[9]);
            totalUsers++;
        }
    }
    fclose(file);
    return totalUsers;
}

int LoadPackages() {
    FILE *file = fopen("packages.txt", "r");
    if(!file) return 0;
    totalPackages = 0;
    char line[2048];
    while(fgets(line, 2048, file) && totalPackages < MAX_PACKAGES) {
        if(strlen(line) < 5) continue;
        char *parts[10];
        char *tok = strtok(line, "|");
        int c = 0;
        while(tok && c < 10) { parts[c++] = tok; tok = strtok(NULL, "|"); }
        
        if(c >= 6) { // Min fields
            packages[totalPackages].id = atoi(parts[0]);
            strcpy(packages[totalPackages].category, parts[1]);
            strcpy(packages[totalPackages].name, parts[2]);
            strcpy(packages[totalPackages].route, parts[3]);
            strcpy(packages[totalPackages].duration, parts[4]);
            packages[totalPackages].price = atof(parts[5]);
            if(c>6) strcpy(packages[totalPackages].season, parts[6]);
            if(c>7) strcpy(packages[totalPackages].highlights, parts[7]);
            if(c>8) strcpy(packages[totalPackages].description, parts[8]);
            if(c>9) packages[totalPackages].rating = atof(parts[9]);
            totalPackages++;
        }
    }
    fclose(file);
    return totalPackages;
}

void SaveUser(struct User *u) {
    FILE *file = fopen("users.txt", "a");
    if(file) {
        fprintf(file, "%s|%s|%s|%s|%s|%s|%s|%.4f|%.4f|%d\n",
            u->username, u->password, u->fullName, u->email, u->city, u->region, u->country, u->latitude, u->longitude, u->isAdmin);
        fclose(file);
    }
}

void SaveBooking(struct Booking *b) {
    FILE *file = fopen("bookings.txt", "a");
    if(file) {
        fprintf(file, "BookingID: %d | Customer: %s | Package: %s\n", b->bookingId, b->customerName, b->packageName);
        fprintf(file, "Hotel: %d stars | Room: %s | Transport: %s | Meal: %s\n", b->hotelStars, b->roomType, b->transport, b->mealPlan);
        fprintf(file, "Add-ons: %s | Total: Rs %.2f | Date: %s\n", b->addons, b->totalCost, b->dateTime);
        fprintf(file, "Phone: %s | CNIC: %s\n", b->phone, b->cnic);
        fprintf(file, "-------------------------------------------\n");
        fclose(file);
    }
}

void DeletePackageLogic(int id) {
    FILE *in = fopen("packages.txt", "r");
    FILE *out = fopen("temp_pkg.txt", "w");
    if(!in || !out) return;
    char line[2048];
    int found = 0;
    while(fgets(line, 2048, in)) {
        if(atoi(line) != id) fprintf(out, "%s", line);
        else found = 1;
    }
    fclose(in); fclose(out);
    remove("packages.txt");
    rename("temp_pkg.txt", "packages.txt");
    if(found) { SetStatus("Package Deleted!"); LoadPackages(); }
    else SetStatus("ID Not Found!");
}

void DeleteUserLogic(char* username) {
    FILE *in = fopen("users.txt", "r");
    FILE *out = fopen("temp_usr.txt", "w");
    if(!in || !out) return;
    char line[512];
    int found = 0;
    while(fgets(line, 512, in)) {
        char copy[512]; strcpy(copy, line);
        char *nm = strtok(copy, "|");
        if(strcmp(nm, username) != 0) fprintf(out, "%s", line);
        else found = 1;
    }
    fclose(in); fclose(out);
    remove("users.txt");
    rename("temp_usr.txt", "users.txt");
    if(found) { SetStatus("User Deleted!"); LoadUsers(); }
    else SetStatus("User Not Found!");
}

void DetectLocation(char *city, char *region, char *country, double *lat, double *lon) {
    // This blocks briefly, unavoidable in simple port without threads
    system("curl -s https://ipinfo.io/json > location.json");
    FILE *file = fopen("location.json", "r");
    strcpy(city, "Unknown"); strcpy(region, "Unknown"); strcpy(country, "Unknown");
    *lat = 0; *lon = 0;
    
    if(file) {
        char buffer[4096];
        int n = fread(buffer, 1, 4096, file);
        buffer[n] = 0;
        fclose(file);
        
        char *ptr;
        if ((ptr = strstr(buffer, "\"city\""))) sscanf(ptr, "\"city\": \"%63[^\"]\"", city);
        if ((ptr = strstr(buffer, "\"region\""))) sscanf(ptr, "\"region\": \"%63[^\"]\"", region);
        if ((ptr = strstr(buffer, "\"country\""))) sscanf(ptr, "\"country\": \"%63[^\"]\"", country);
        if ((ptr = strstr(buffer, "\"loc\""))) {
            char loc[64];
            sscanf(ptr, "\"loc\": \"%63[^\"]\"", loc);
            sscanf(loc, "%lf,%lf", lat, lon);
        }
    }
}

/* ==========================================
   MAIN ENTRY
   ========================================== */
int main(void) {
    srand(time(0));
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Tourism Management System (Raylib)");
    SetTargetFPS(60);
    
    // Initial Load
    LoadData();
    
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(THEME_BG);
        
        DrawHeader();
        
        switch(currentState) {
            case STATE_LOGIN: UpdateDrawLogin(); break;
            case STATE_REGISTER: UpdateDrawRegister(); break;
            case STATE_DASHBOARD_USER: 
            case STATE_DASHBOARD_ADMIN: UpdateDrawDashboard(); break;
            case STATE_VIEW_PACKAGES: UpdateDrawPackageList(); break;
            case STATE_PACKAGE_DETAILS: UpdateDrawPackageDetails(); break;
            case STATE_BOOKING_FORM: UpdateDrawBookingForm(); break;
            case STATE_VIEW_BOOKINGS: UpdateDrawBookings(); break;
            case STATE_ADD_PACKAGE: UpdateDrawAddPackage(); break;
            case STATE_DELETE_PACKAGE:
            case STATE_DELETE_USER: UpdateDrawDeleteOp(); break;
        }
        
        DrawStatusMessage();
        
        EndDrawing();
    }
    
    CloseWindow();
    return 0;
}