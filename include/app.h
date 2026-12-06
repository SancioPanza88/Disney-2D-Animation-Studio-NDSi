#pragma once
// Disney 2D Animation Studio - application state and UI layout.
// Bottom (touch) screen layout, 256x192:
//   y 0..13    mode tab bar
//   y 14..138  workspace of the active mode
//   y 139..161 timeline frame cells
//   y 162..191 transport controls
// Top screen is the live animation preview.
#include "model.h"
#include "screen.h"
#include "font.h"
#include "drawing.h"
#include "imageio.h"
#include "projectio.h"
#include <string>
#include <vector>

namespace d2a {

enum Mode { MODE_DRAW = 0, MODE_LAYERS, MODE_SPRITE, MODE_KEYS, MODE_FILE, MODE_PROJ, MODE_COUNT };
enum Tool {
    TOOL_PENCIL = 0, TOOL_BRUSH, TOOL_ERASE, TOOL_LINE, TOOL_RECT, TOOL_OVAL,
    TOOL_FILL, TOOL_PICK, TOOL_SELECT, TOOL_MOVE, TOOL_ZOOM, TOOL_COUNT
};
// keyboard targets
enum { KB_PROJECT_NAME = 0, KB_SAVE_AS, KB_LAYER_RENAME, KB_NEW_PROJECT };
// confirm actions
enum {
    CONF_NONE = 0, CONF_NEW_PROJECT, CONF_LOAD_PROJECT, CONF_DELETE_FRAME,
    CONF_DELETE_LAYER, CONF_DELETE_TRACK, CONF_DELETE_SPRITE, CONF_CLEAR_LAYER
};
// export kinds
enum { EXP_NONE = 0, EXP_BMP, EXP_PNG };

struct DirEntry {
    std::string name;
    std::string fullPath;
    bool isDir = false;
    uint32_t size = 0;
};

struct UndoEntry {
    int frame = 0, layer = 0;
    std::vector<uint16_t> before;
};

struct App {
    FB top, bottom;
    Project proj;
    std::string projectPath;   // last saved .d2a path (empty = never saved)
    bool sdOk = false;
    bool dirty = false;

    int mode = MODE_DRAW;
    int curFrame = 0, curLayer = 0;

    // tools / colour
    int tool = TOOL_PENCIL;
    int curR = 30, curG = 30, curB = 34;
    int swatchSel = -1;        // highlighted palette swatch (0..15 std, 16..23 custom)
    int customTarget = 0;
    int zoom = 1;
    float panX = 0, panY = 0;  // canvas coords at viewport top-left
    int previewZoom = 1;
    float previewPanX = 0, previewPanY = 0;

    // playback
    bool playing = false;
    int playCountdown = 0;
    bool flipMode = false, flipAlt = false;
    int frameScroll = 0;

    // touch state (valid during one iteration)
    int tx = 0, ty = 0;
    bool tHeld = false, tDown = false, tUp = false;
    bool prevHeld = false;
    int prevTx = 0, prevTy = 0;
    int heldFrames = 0;

    // stroke state
    bool strokeActive = false;
    int strokeStartX = 0, strokeStartY = 0, strokeLastX = 0, strokeLastY = 0;
    std::vector<uint16_t> strokeBackup;
    bool strokeBackupValid = false;
    bool selDragActive = false;
    bool panDragActive = false;
    int panStartTx = 0, panStartTy = 0;
    float panStartX = 0, panStartY = 0;

    // selection / clipboard / floating move
    bool hasSel = false;
    int selX = 0, selY = 0, selW = 0, selH = 0;
    std::vector<uint16_t> clipboard;
    int clipW = 0, clipH = 0;
    bool floating = false;
    std::vector<uint16_t> floatPx;
    int floatW = 0, floatH = 0, floatX = 0, floatY = 0;
    bool floatDrag = false;
    int floatGrabDX = 0, floatGrabDY = 0;

    std::vector<UndoEntry> undoStack, redoStack;

    // compositing buffers (CANVAS_W x CANVAS_H)
    std::vector<uint16_t> compCur, compTmpA, compTmpB;

    // sprite mode
    int selImageIdx = 0, selSpriteIdx = -1;
    int spriteStep = 1; // 1 or 10
    bool spriteDragging = false;
    int spriteDragPrevX = 0, spriteDragPrevY = 0;

    // keys mode
    int selTrackIdx = -1;

    // file browser
    std::string browserPath = "/";
    std::vector<DirEntry> entries;
    int browserSel = 0, browserScroll = 0;
    bool seqMode = false;
    std::vector<std::string> seqChecked;
    ImageAsset thumbCache;
    std::string thumbForPath;
    bool thumbTried = false;

    // sprite-sheet editor
    bool sheetOpen = false;
    ImageAsset sheetImg;
    std::string sheetPath;
    int sheetCols = 2, sheetRows = 2, sheetFW = 32, sheetFH = 32;
    int sheetMargin = 0, sheetSpacing = 0;
    std::vector<char> sheetCellOn;
    int sheetCellCursor = 0;

    // modals
    bool kbOpen = false;
    int kbTarget = KB_PROJECT_NAME;
    std::string kbText;
    bool helpOpen = false;
    int helpPage = 0;
    bool confirmOpen = false;
    std::string confirmMsg;
    int confirmAction = CONF_NONE;
    int confirmParam = 0;
    std::string confirmPath;

    // export (executed one frame after the request so the status is visible)
    int pendingExport = EXP_NONE;

    std::string statusMsg = "Loading...";
    int statusTtl = 0;
    int vcount = 0;

    // --- lifecycle ---
    void initScreens();
    void run();

    // --- frame drawing ---
    void drawTop();
    void drawBottom();
    void drawTabBar();
    void drawTimeline();
    void drawStatusStrip(FB& fb, int y);
    int topDisplayFrame() const;
    void renderEditorInto(uint16_t* out); // onion + current + floating overlay

    // --- widgets (methods use current touch state) ---
    bool hit(int x, int y, int w, int h) const;
    bool pressDelta(int x, int y, int w, int h) const; // down or held-repeat
    void btn(int x, int y, int w, int h, const char* label, bool selected = false, bool enabled = true);
    void segBtn(int x, int y, int w, int h, const char* label, bool selected, bool enabled = true);
    // Draws [- value +] in (x,y,w,h); returns -1/0/+1 steps requested.
    int stepper(int x, int y, int w, int h, const char* valueText);

    // --- draw-mode canvas mapping ---
    static const int DVX = 64, DVY = 34, DVW = 128, DVH = 88;
    float viewScale() const { return 0.75f * (float)zoom; }
    bool viewToCanvas(int vx, int vy, int& cx, int& cy) const;
    void canvasToView(int cx, int cy, int& vx, int& vy) const;
    void clampPan();

    // --- modes ---
    void drawDrawMode();
    void drawLayersMode();
    void drawSpriteMode();
    void drawKeysMode();
    void drawFileMode();
    void drawProjMode();
    void touchDrawMode();
    void touchLayersMode();
    void touchSpriteMode();
    void touchKeysMode();
    void touchFileMode();
    void touchProjMode();
    void drawSheetEditor();
    void touchSheetEditor();
    void primaryAction();

    // --- modals ---
    void drawKeyboard();
    void touchKeyboard();
    void openKeyboard(int target, const std::string& initial);
    void drawHelp();
    void touchHelp();
    void drawConfirm();
    void touchConfirm();
    void askConfirm(int action, const std::string& msg, const std::string& path = "");
    void doConfirmAction();

    // --- project / editing operations ---
    void setStatus(const std::string& s);
    void clampState();
    uint16_t* curBitmap(bool alloc);
    bool curLayerLocked() const;
    uint16_t currentColor() const { return packRGB(curR, curG, curB); }
    void setColor5551(uint16_t c);
    void pushUndo();
    void doUndo();
    void doRedo();
    void strokeBegin(int cx, int cy);
    void strokeDrag(int cx, int cy);
    void strokeEnd(bool cancel);
    void applyShapePreview(int cx, int cy);
    void commitStrokeIfNeeded();
    void copySelection(bool eraseSource);
    void stampClipboard();
    void clearCurrentLayer();
    void addFrameAt(int at);
    void duplicateCurrentFrame();
    void deleteCurrentFrame();
    void moveCurrentFrame(int dir);

    // --- sprite / key helpers ---
    SpriteInst* selSprite();
    const SpriteInst* selSprite() const;
    void addSpriteFromSelectedImage();
    void deleteSelectedSprite();
    void cycleSpriteParent(int dir);
    Keyframe* keyAtCurrentFrame(KeyTrack& tr); // nullptr if none at curFrame
    Keyframe* ensureKeyAtCurrentFrame(KeyTrack& tr, const EvalSprite& from);

    // --- file / storage ---
    void ensureStorageDirs();
    void refreshBrowser();
    void browserEnter(const std::string& path);
    bool isSeqChecked(const std::string& full) const;
    void toggleSeqChecked(const std::string& full);
    bool addImageAsset(const ImageAsset& img, std::string& err);
    void importSelectedImage(bool place);
    void importSequence(bool asDrawnFrames);
    void openSheetEditor(const std::string& path);
    void splitSheet(bool asFrames);
    void saveProjectTo(const std::string& path);
    void loadProjectFrom(const std::string& path);
    void newProject(const std::string& name);
    void exportAllFrames(int kind);
    std::string savedProjectDefaultName() const;
};

inline std::string intStr(int v) {
    char buf[16];
    // manual conversion (tiny, no printf dependency surprises on DS newlib)
    bool neg = v < 0;
    unsigned int u = neg ? (unsigned int)(-(v + 1)) + 1u : (unsigned int)v;
    char rev[12];
    int n = 0;
    if (u == 0) rev[n++] = '0';
    while (u) { rev[n++] = (char)('0' + (u % 10)); u /= 10; }
    int o = 0;
    if (neg) buf[o++] = '-';
    while (n) buf[o++] = rev[--n];
    buf[o] = 0;
    return std::string(buf);
}

} // namespace d2a
