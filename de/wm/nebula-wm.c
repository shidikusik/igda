/*
 * nebula-wm — оконный менеджер рабочей среды Nebula (Nebula OS).
 *
 * Классический стековый (stacking) reparenting-WM:
 *   - рамки окон с заголовком, кнопками "развернуть" и "закрыть";
 *   - перетаскивание за заголовок, Alt+ЛКМ — перемещение, Alt+ПКМ — размер;
 *   - Alt+Tab — переключение окон, Alt+F4 / Super+Q — закрыть;
 *   - Super+Enter / Ctrl+Alt+T — терминал, Super+Space — меню приложений,
 *     Super+E — файловый менеджер, Super+M / двойной клик — развернуть;
 *   - минимально необходимый EWMH (_NET_CLIENT_LIST, _NET_ACTIVE_WINDOW,
 *     _NET_WM_STATE_HIDDEN и т.д.), чтобы работали панель и её таскбар.
 *
 * Сборка: gcc -O2 -Wall -o nebula-wm nebula-wm.c -lX11
 */

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/cursorfont.h>
#include <X11/XKBlib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define TITLE_H      30
#define BTN_W        34
#define FRAME_BORDER 1
#define MAX_TITLE    255

/* Палитра Nebula */
#define COL_TITLE_ACTIVE    "#3b4270"
#define COL_TITLE_INACTIVE  "#20233a"
#define COL_TEXT_ACTIVE     "#f2f3fb"
#define COL_TEXT_INACTIVE   "#8b90ad"
#define COL_BORDER_ACTIVE   "#7c5cff"
#define COL_BORDER_INACTIVE "#2a2d47"
#define COL_BTN_CLOSE       "#e05f65"
#define COL_ROOT_BG         "#12141f"

enum {
    AtomWMProtocols, AtomWMDelete, AtomWMState, AtomWMChangeState,
    AtomWMTakeFocus,
    AtomNetSupported, AtomNetSupportingCheck, AtomNetWMName,
    AtomNetActiveWindow, AtomNetClientList, AtomNetCloseWindow,
    AtomNetWMState, AtomNetWMStateHidden, AtomNetWMStateMaxV,
    AtomNetWMStateMaxH, AtomNetWMWindowType, AtomNetWMTypeDock,
    AtomNetWMTypeDesktop, AtomNetWMTypeSplash, AtomNetWMTypeNotify,
    AtomNetWMTypeToolbar, AtomNetWMTypeMenu, AtomNetWMTypeDialog,
    AtomNetWMStrut, AtomNetWMStrutPartial, AtomNetWorkarea,
    AtomUTF8String,
    AtomCount
};

static const char *atom_names[AtomCount] = {
    "WM_PROTOCOLS", "WM_DELETE_WINDOW", "WM_STATE", "WM_CHANGE_STATE",
    "WM_TAKE_FOCUS",
    "_NET_SUPPORTED", "_NET_SUPPORTING_WM_CHECK", "_NET_WM_NAME",
    "_NET_ACTIVE_WINDOW", "_NET_CLIENT_LIST", "_NET_CLOSE_WINDOW",
    "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN", "_NET_WM_STATE_MAXIMIZED_VERT",
    "_NET_WM_STATE_MAXIMIZED_HORZ", "_NET_WM_WINDOW_TYPE",
    "_NET_WM_WINDOW_TYPE_DOCK", "_NET_WM_WINDOW_TYPE_DESKTOP",
    "_NET_WM_WINDOW_TYPE_SPLASH", "_NET_WM_WINDOW_TYPE_NOTIFICATION",
    "_NET_WM_WINDOW_TYPE_TOOLBAR", "_NET_WM_WINDOW_TYPE_MENU",
    "_NET_WM_WINDOW_TYPE_DIALOG",
    "_NET_WM_STRUT", "_NET_WM_STRUT_PARTIAL", "_NET_WORKAREA",
    "UTF8_STRING",
};

typedef struct Client {
    Window win;
    Window frame;
    int x, y, w, h;              /* геометрия рамки */
    int old_x, old_y, old_w, old_h;
    int maximized;
    int iconified;
    int ignore_unmaps;
    char title[MAX_TITLE + 1];
    struct Client *next;
} Client;

static Display *dpy;
static Window root;
static int screen;
static int screen_w, screen_h;
static Client *clients = NULL;
static Client *focused = NULL;
static Atom atoms[AtomCount];
static Window check_win;
static GC gc;
static XFontStruct *font;
static Cursor cur_normal, cur_move, cur_resize;
static unsigned long col_title_a, col_title_i, col_text_a, col_text_i,
                     col_border_a, col_border_i, col_btn_close, col_root;
static int running = 1;
static int other_wm = 0;
/* Отступы рабочей области (панель и прочие доки) */
static int strut_top = 0, strut_bottom = 0, strut_left = 0, strut_right = 0;

/* Состояние перетаскивания */
static Client *drag_client = NULL;
static int drag_mode = 0; /* 0 — нет, 1 — перемещение, 2 — размер */
static int drag_start_x, drag_start_y;
static int drag_orig_x, drag_orig_y, drag_orig_w, drag_orig_h;
static Time last_title_click = 0;

static void spawn(const char *cmd);
static void focus_client(Client *c);
static void update_client_list(void);
static void redraw_frame(Client *c);

static int xerror_ignore(Display *d, XErrorEvent *e) {
    (void)d; (void)e;
    return 0;
}

static int xerror_startup(Display *d, XErrorEvent *e) {
    (void)d;
    if (e->error_code == BadAccess)
        other_wm = 1;
    return 0;
}

static unsigned long get_color(const char *name) {
    XColor c;
    Colormap cmap = DefaultColormap(dpy, screen);
    if (!XAllocNamedColor(dpy, cmap, name, &c, &c))
        return BlackPixel(dpy, screen);
    return c.pixel;
}

static Client *find_client(Window w) {
    Client *c;
    for (c = clients; c; c = c->next)
        if (c->win == w)
            return c;
    return NULL;
}

static Client *find_by_frame(Window w) {
    Client *c;
    for (c = clients; c; c = c->next)
        if (c->frame == w)
            return c;
    return NULL;
}

static void set_wm_state(Client *c, long state) {
    long data[2] = { state, None };
    XChangeProperty(dpy, c->win, atoms[AtomWMState], atoms[AtomWMState], 32,
                    PropModeReplace, (unsigned char *)data, 2);
}

static void set_net_hidden(Client *c, int hidden) {
    if (hidden) {
        Atom v = atoms[AtomNetWMStateHidden];
        XChangeProperty(dpy, c->win, atoms[AtomNetWMState], XA_ATOM, 32,
                        PropModeReplace, (unsigned char *)&v, 1);
    } else {
        XDeleteProperty(dpy, c->win, atoms[AtomNetWMState]);
    }
}

static Atom get_atom_prop(Window w, Atom prop) {
    Atom type, result = None;
    int fmt;
    unsigned long n, remain;
    unsigned char *data = NULL;
    if (XGetWindowProperty(dpy, w, prop, 0, 1, False, XA_ATOM, &type, &fmt,
                           &n, &remain, &data) == Success && data) {
        if (n > 0)
            result = *(Atom *)data;
        XFree(data);
    }
    return result;
}

static int is_unmanaged_type(Window w) {
    Atom t = get_atom_prop(w, atoms[AtomNetWMWindowType]);
    return t == atoms[AtomNetWMTypeDock] || t == atoms[AtomNetWMTypeDesktop]
        || t == atoms[AtomNetWMTypeSplash] || t == atoms[AtomNetWMTypeNotify]
        || t == atoms[AtomNetWMTypeToolbar] || t == atoms[AtomNetWMTypeMenu];
}

static void read_struts(Window w) {
    Atom type;
    int fmt;
    unsigned long n, remain;
    unsigned char *data = NULL;
    long *s;
    /* _NET_WM_STRUT_PARTIAL (12) либо _NET_WM_STRUT (4): left,right,top,bottom */
    if (XGetWindowProperty(dpy, w, atoms[AtomNetWMStrutPartial], 0, 12, False,
                           XA_CARDINAL, &type, &fmt, &n, &remain,
                           &data) != Success || !data) {
        if (XGetWindowProperty(dpy, w, atoms[AtomNetWMStrut], 0, 4, False,
                               XA_CARDINAL, &type, &fmt, &n, &remain,
                               &data) != Success || !data)
            return;
    }
    if (n >= 4) {
        s = (long *)data;
        if (s[0] > strut_left)   strut_left   = (int)s[0];
        if (s[1] > strut_right)  strut_right  = (int)s[1];
        if (s[2] > strut_top)    strut_top    = (int)s[2];
        if (s[3] > strut_bottom) strut_bottom = (int)s[3];
    }
    XFree(data);
    /* публикуем рабочую область для приложений */
    {
        long wa[4] = { strut_left, strut_top,
                       screen_w - strut_left - strut_right,
                       screen_h - strut_top - strut_bottom };
        XChangeProperty(dpy, root, atoms[AtomNetWorkarea], XA_CARDINAL, 32,
                        PropModeReplace, (unsigned char *)wa, 4);
    }
}

static void fetch_title(Client *c) {
    Atom type;
    int fmt;
    unsigned long n, remain;
    unsigned char *data = NULL;
    c->title[0] = '\0';
    if (XGetWindowProperty(dpy, c->win, atoms[AtomNetWMName], 0, MAX_TITLE,
                           False, atoms[AtomUTF8String], &type, &fmt, &n,
                           &remain, &data) == Success && data) {
        strncpy(c->title, (char *)data, MAX_TITLE);
        c->title[MAX_TITLE] = '\0';
        XFree(data);
    }
    if (!c->title[0]) {
        char *name = NULL;
        if (XFetchName(dpy, c->win, &name) && name) {
            strncpy(c->title, name, MAX_TITLE);
            c->title[MAX_TITLE] = '\0';
            XFree(name);
        }
    }
    if (!c->title[0])
        strcpy(c->title, "Без имени");
}

static void redraw_frame(Client *c) {
    int active = (c == focused);
    unsigned long bg = active ? col_title_a : col_title_i;
    unsigned long fg = active ? col_text_a : col_text_i;
    int y_text;
    int tx;

    XSetWindowBorder(dpy, c->frame, active ? col_border_a : col_border_i);
    XSetForeground(dpy, gc, bg);
    XFillRectangle(dpy, c->frame, gc, 0, 0, c->w, TITLE_H);

    /* заголовок */
    XSetForeground(dpy, gc, fg);
    y_text = (TITLE_H + font->ascent - font->descent) / 2;
    tx = 10;
    {
        int max_w = c->w - 2 * BTN_W - 20;
        int len = (int)strlen(c->title);
        while (len > 0 && XTextWidth(font, c->title, len) > max_w)
            len--;
        if (len > 0)
            XDrawString(dpy, c->frame, gc, tx, y_text, c->title, len);
    }

    /* кнопка "развернуть": квадрат */
    {
        int bx = c->w - 2 * BTN_W;
        int cx = bx + BTN_W / 2;
        int cy = TITLE_H / 2;
        XSetForeground(dpy, gc, fg);
        XDrawRectangle(dpy, c->frame, gc, cx - 5, cy - 5, 10, 10);
    }
    /* кнопка "закрыть": крест */
    {
        int bx = c->w - BTN_W;
        int cx = bx + BTN_W / 2;
        int cy = TITLE_H / 2;
        XSetForeground(dpy, gc, active ? col_btn_close : fg);
        XDrawLine(dpy, c->frame, gc, cx - 5, cy - 5, cx + 5, cy + 5);
        XDrawLine(dpy, c->frame, gc, cx - 5, cy + 5, cx + 5, cy - 5);
    }
}

static void update_client_list(void) {
    Window wins[256];
    int n = 0;
    Client *c;
    for (c = clients; c && n < 256; c = c->next)
        wins[n++] = c->win;
    XChangeProperty(dpy, root, atoms[AtomNetClientList], XA_WINDOW, 32,
                    PropModeReplace, (unsigned char *)wins, n);
}

static void set_active_prop(Window w) {
    XChangeProperty(dpy, root, atoms[AtomNetActiveWindow], XA_WINDOW, 32,
                    PropModeReplace, (unsigned char *)&w, 1);
}

static void grab_client_buttons(Client *c, int focused_now) {
    XUngrabButton(dpy, AnyButton, AnyModifier, c->win);
    if (!focused_now)
        XGrabButton(dpy, AnyButton, AnyModifier, c->win, False,
                    ButtonPressMask, GrabModeSync, GrabModeSync, None, None);
    /* Alt+ЛКМ — перемещение, Alt+ПКМ — размер (работают всегда) */
    XGrabButton(dpy, Button1, Mod1Mask, c->win, False, ButtonPressMask,
                GrabModeAsync, GrabModeAsync, None, None);
    XGrabButton(dpy, Button3, Mod1Mask, c->win, False, ButtonPressMask,
                GrabModeAsync, GrabModeAsync, None, None);
}

static void focus_client(Client *c) {
    Client *prev = focused;
    if (c && c->iconified)
        return;
    focused = c;
    if (prev && prev != c) {
        grab_client_buttons(prev, 0);
        redraw_frame(prev);
    }
    if (c) {
        XSetInputFocus(dpy, c->win, RevertToPointerRoot, CurrentTime);
        XRaiseWindow(dpy, c->frame);
        grab_client_buttons(c, 1);
        redraw_frame(c);
        set_active_prop(c->win);
    } else {
        XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
        set_active_prop(None);
    }
}

static void send_configure(Client *c) {
    XConfigureEvent ce;
    ce.type = ConfigureNotify;
    ce.display = dpy;
    ce.event = c->win;
    ce.window = c->win;
    ce.x = c->x;
    ce.y = c->y + TITLE_H;
    ce.width = c->w;
    ce.height = c->h - TITLE_H;
    ce.border_width = 0;
    ce.above = None;
    ce.override_redirect = False;
    XSendEvent(dpy, c->win, False, StructureNotifyMask, (XEvent *)&ce);
}

static void move_resize(Client *c, int x, int y, int w, int h) {
    if (w < 120) w = 120;
    if (h < TITLE_H + 60) h = TITLE_H + 60;
    c->x = x; c->y = y; c->w = w; c->h = h;
    XMoveResizeWindow(dpy, c->frame, x, y, w, h);
    XResizeWindow(dpy, c->win, w, h - TITLE_H);
    send_configure(c);
}

static void maximize_toggle(Client *c) {
    if (!c)
        return;
    if (!c->maximized) {
        c->old_x = c->x; c->old_y = c->y;
        c->old_w = c->w; c->old_h = c->h;
        move_resize(c, strut_left, strut_top,
                    screen_w - strut_left - strut_right - 2 * FRAME_BORDER,
                    screen_h - strut_top - strut_bottom - 2 * FRAME_BORDER);
        c->maximized = 1;
        {
            Atom v[2] = { atoms[AtomNetWMStateMaxV], atoms[AtomNetWMStateMaxH] };
            XChangeProperty(dpy, c->win, atoms[AtomNetWMState], XA_ATOM, 32,
                            PropModeReplace, (unsigned char *)v, 2);
        }
    } else {
        move_resize(c, c->old_x, c->old_y, c->old_w, c->old_h);
        c->maximized = 0;
        XDeleteProperty(dpy, c->win, atoms[AtomNetWMState]);
    }
    redraw_frame(c);
}

static void iconify(Client *c) {
    if (!c || c->iconified)
        return;
    c->iconified = 1;
    c->ignore_unmaps++;
    XUnmapWindow(dpy, c->frame);
    XUnmapWindow(dpy, c->win);
    set_wm_state(c, IconicState);
    set_net_hidden(c, 1);
    if (focused == c) {
        focused = NULL;
        focus_client(NULL);
    }
}

static void deiconify(Client *c) {
    if (!c)
        return;
    if (c->iconified) {
        c->iconified = 0;
        XMapWindow(dpy, c->win);
        XMapWindow(dpy, c->frame);
        set_wm_state(c, NormalState);
        set_net_hidden(c, 0);
    }
    focus_client(c);
}

static void close_client(Client *c) {
    Atom *protos = NULL;
    int n = 0, i, supports_delete = 0;
    if (!c)
        return;
    if (XGetWMProtocols(dpy, c->win, &protos, &n)) {
        for (i = 0; i < n; i++)
            if (protos[i] == atoms[AtomWMDelete])
                supports_delete = 1;
        XFree(protos);
    }
    if (supports_delete) {
        XEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.xclient.type = ClientMessage;
        ev.xclient.window = c->win;
        ev.xclient.message_type = atoms[AtomWMProtocols];
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = atoms[AtomWMDelete];
        ev.xclient.data.l[1] = CurrentTime;
        XSendEvent(dpy, c->win, False, NoEventMask, &ev);
    } else {
        XKillClient(dpy, c->win);
    }
}

static void manage(Window w, int already_mapped) {
    Client *c;
    XWindowAttributes wa;
    XSetWindowAttributes swa;
    int x, y;
    unsigned int fw, fh;

    if (find_client(w))
        return;
    if (!XGetWindowAttributes(dpy, w, &wa))
        return;
    if (wa.override_redirect)
        return;
    if (is_unmanaged_type(w)) {
        /* доки/панели/сплэши не оформляем: читаем их struts и просто показываем */
        read_struts(w);
        XSelectInput(dpy, w, PropertyChangeMask);
        XMapWindow(dpy, w);
        return;
    }

    c = calloc(1, sizeof(Client));
    if (!c)
        return;
    c->win = w;

    fw = (unsigned int)(wa.width > 0 ? wa.width : 640);
    fh = (unsigned int)(wa.height > 0 ? wa.height : 480) + TITLE_H;
    if ((int)fw > screen_w - strut_left - strut_right - 20)
        fw = (unsigned int)(screen_w - strut_left - strut_right - 20);
    if ((int)fh > screen_h - strut_top - strut_bottom - 20)
        fh = (unsigned int)(screen_h - strut_top - strut_bottom - 20);

    /* размещение: указанная позиция либо по центру рабочей области */
    x = wa.x; y = wa.y;
    if (x <= 0 && y <= 0) {
        x = strut_left + (screen_w - strut_left - strut_right - (int)fw) / 2;
        y = strut_top + (screen_h - strut_top - strut_bottom - (int)fh) / 2;
        if (x < strut_left) x = strut_left;
        if (y < strut_top) y = strut_top;
    }
    if (y < strut_top) y = strut_top;

    c->x = x; c->y = y; c->w = (int)fw; c->h = (int)fh;

    swa.background_pixel = col_title_i;
    swa.border_pixel = col_border_i;
    swa.event_mask = SubstructureRedirectMask | SubstructureNotifyMask |
                     ExposureMask | ButtonPressMask | ButtonReleaseMask |
                     PointerMotionMask | EnterWindowMask;
    c->frame = XCreateWindow(dpy, root, x, y, fw, fh, FRAME_BORDER,
                             CopyFromParent, InputOutput, CopyFromParent,
                             CWBackPixel | CWBorderPixel | CWEventMask, &swa);

    XAddToSaveSet(dpy, w);
    XSetWindowBorderWidth(dpy, w, 0);
    XSelectInput(dpy, w, PropertyChangeMask | StructureNotifyMask);
    XReparentWindow(dpy, w, c->frame, 0, TITLE_H);
    XResizeWindow(dpy, w, fw, fh - TITLE_H);
    if (already_mapped)
        c->ignore_unmaps++;

    fetch_title(c);
    c->next = clients;
    clients = c;

    grab_client_buttons(c, 0);
    XMapWindow(dpy, w);
    XMapWindow(dpy, c->frame);
    set_wm_state(c, NormalState);
    send_configure(c);
    update_client_list();
    focus_client(c);
}

static void unmanage(Client *c, int destroyed) {
    Client **p;
    for (p = &clients; *p && *p != c; p = &(*p)->next)
        ;
    if (*p)
        *p = c->next;
    if (!destroyed) {
        XGrabServer(dpy);
        XSetErrorHandler(xerror_ignore);
        XReparentWindow(dpy, c->win, root, c->x, c->y);
        XRemoveFromSaveSet(dpy, c->win);
        set_wm_state(c, WithdrawnState);
        XSync(dpy, False);
        XUngrabServer(dpy);
    }
    XDestroyWindow(dpy, c->frame);
    if (focused == c) {
        focused = NULL;
        focus_client(clients);
    }
    if (drag_client == c) {
        drag_client = NULL;
        drag_mode = 0;
    }
    free(c);
    update_client_list();
}

static void cycle_focus(void) {
    Client *c;
    if (!clients)
        return;
    c = focused ? (focused->next ? focused->next : clients) : clients;
    /* пропускаем свёрнутые */
    {
        Client *start = c;
        while (c->iconified) {
            c = c->next ? c->next : clients;
            if (c == start)
                return;
        }
    }
    deiconify(c);
}

static void spawn(const char *cmd) {
    pid_t pid = fork();
    if (pid == 0) {
        if (dpy)
            close(ConnectionNumber(dpy));
        setsid();
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
}

static void grab_key(KeySym sym, unsigned int mod) {
    KeyCode code = XKeysymToKeycode(dpy, sym);
    unsigned int variants[4] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
    int i;
    if (!code)
        return;
    for (i = 0; i < 4; i++)
        XGrabKey(dpy, code, mod | variants[i], root, True,
                 GrabModeAsync, GrabModeAsync);
}

static void setup_keys(void) {
    grab_key(XK_Tab, Mod1Mask);                       /* Alt+Tab */
    grab_key(XK_F4, Mod1Mask);                        /* Alt+F4 */
    grab_key(XK_Return, Mod4Mask);                    /* Super+Enter */
    grab_key(XK_t, ControlMask | Mod1Mask);           /* Ctrl+Alt+T */
    grab_key(XK_space, Mod4Mask);                     /* Super+Space */
    grab_key(XK_d, Mod4Mask);                         /* Super+D */
    grab_key(XK_e, Mod4Mask);                         /* Super+E */
    grab_key(XK_m, Mod4Mask);                         /* Super+M */
    grab_key(XK_q, Mod4Mask);                         /* Super+Q */
}

static void handle_key(XKeyEvent *e) {
    KeySym sym = XkbKeycodeToKeysym(dpy, (KeyCode)e->keycode, 0, 0);
    unsigned int mod = e->state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);

    if (sym == XK_Tab && mod == Mod1Mask)
        cycle_focus();
    else if (sym == XK_F4 && mod == Mod1Mask)
        close_client(focused);
    else if (sym == XK_q && mod == Mod4Mask)
        close_client(focused);
    else if ((sym == XK_Return && mod == Mod4Mask) ||
             (sym == XK_t && mod == (ControlMask | Mod1Mask)))
        spawn("nebula-term");
    else if ((sym == XK_space || sym == XK_d) && mod == Mod4Mask)
        spawn("nebula-launcher");
    else if (sym == XK_e && mod == Mod4Mask)
        spawn("nebula-files");
    else if (sym == XK_m && mod == Mod4Mask)
        maximize_toggle(focused);
}

static void begin_drag(Client *c, int mode, int root_x, int root_y) {
    drag_client = c;
    drag_mode = mode;
    drag_start_x = root_x;
    drag_start_y = root_y;
    drag_orig_x = c->x; drag_orig_y = c->y;
    drag_orig_w = c->w; drag_orig_h = c->h;
    XGrabPointer(dpy, root, False,
                 PointerMotionMask | ButtonReleaseMask, GrabModeAsync,
                 GrabModeAsync, None,
                 mode == 1 ? cur_move : cur_resize, CurrentTime);
}

static void handle_button_frame(Client *c, XButtonEvent *e) {
    focus_client(c);
    if (e->y >= TITLE_H)
        return;
    if (e->x >= c->w - BTN_W) {
        close_client(c);
        return;
    }
    if (e->x >= c->w - 2 * BTN_W) {
        maximize_toggle(c);
        return;
    }
    /* двойной клик по заголовку — развернуть */
    if (e->time - last_title_click < 350) {
        last_title_click = 0;
        maximize_toggle(c);
        return;
    }
    last_title_click = e->time;
    begin_drag(c, 1, e->x_root, e->y_root);
}

static void handle_motion(XMotionEvent *e) {
    int dx, dy;
    if (!drag_client || !drag_mode)
        return;
    /* сжимаем очередь событий движения */
    while (XCheckTypedEvent(dpy, MotionNotify, (XEvent *)e))
        ;
    dx = e->x_root - drag_start_x;
    dy = e->y_root - drag_start_y;
    if (drag_mode == 1) {
        drag_client->maximized = 0;
        move_resize(drag_client, drag_orig_x + dx, drag_orig_y + dy,
                    drag_client->w, drag_client->h);
    } else {
        drag_client->maximized = 0;
        move_resize(drag_client, drag_orig_x, drag_orig_y,
                    drag_orig_w + dx, drag_orig_h + dy);
    }
}

static void handle_client_message(XClientMessageEvent *e) {
    Client *c = find_client(e->window);
    if (e->message_type == atoms[AtomNetActiveWindow]) {
        if (c)
            deiconify(c);
    } else if (e->message_type == atoms[AtomWMChangeState]) {
        if (c && e->data.l[0] == IconicState)
            iconify(c);
    } else if (e->message_type == atoms[AtomNetCloseWindow]) {
        if (c)
            close_client(c);
    } else if (e->message_type == atoms[AtomNetWMState]) {
        if (c && ((Atom)e->data.l[1] == atoms[AtomNetWMStateMaxV] ||
                  (Atom)e->data.l[2] == atoms[AtomNetWMStateMaxV]))
            maximize_toggle(c);
    }
}

static void scan_existing(void) {
    Window d1, d2, *wins = NULL;
    unsigned int n, i;
    XWindowAttributes wa;
    if (!XQueryTree(dpy, root, &d1, &d2, &wins, &n))
        return;
    for (i = 0; i < n; i++) {
        if (!XGetWindowAttributes(dpy, wins[i], &wa))
            continue;
        if (wa.override_redirect || wa.map_state != IsViewable)
            continue;
        manage(wins[i], 1);
    }
    if (wins)
        XFree(wins);
}

static void setup_ewmh(void) {
    Atom supported[12];
    int n = 0;
    supported[n++] = atoms[AtomNetSupported];
    supported[n++] = atoms[AtomNetSupportingCheck];
    supported[n++] = atoms[AtomNetWMName];
    supported[n++] = atoms[AtomNetActiveWindow];
    supported[n++] = atoms[AtomNetClientList];
    supported[n++] = atoms[AtomNetCloseWindow];
    supported[n++] = atoms[AtomNetWMState];
    supported[n++] = atoms[AtomNetWMStateHidden];
    supported[n++] = atoms[AtomNetWMStateMaxV];
    supported[n++] = atoms[AtomNetWMStateMaxH];
    supported[n++] = atoms[AtomNetWMStrutPartial];
    supported[n++] = atoms[AtomNetWorkarea];
    XChangeProperty(dpy, root, atoms[AtomNetSupported], XA_ATOM, 32,
                    PropModeReplace, (unsigned char *)supported, n);

    check_win = XCreateSimpleWindow(dpy, root, -1, -1, 1, 1, 0, 0, 0);
    XChangeProperty(dpy, root, atoms[AtomNetSupportingCheck], XA_WINDOW, 32,
                    PropModeReplace, (unsigned char *)&check_win, 1);
    XChangeProperty(dpy, check_win, atoms[AtomNetSupportingCheck], XA_WINDOW,
                    32, PropModeReplace, (unsigned char *)&check_win, 1);
    XChangeProperty(dpy, check_win, atoms[AtomNetWMName],
                    atoms[AtomUTF8String], 8, PropModeReplace,
                    (unsigned char *)"Nebula WM", 9);
}

static void sigchld_handler(int sig) {
    (void)sig;
    while (waitpid(-1, NULL, WNOHANG) > 0)
        ;
}

int main(void) {
    XEvent ev;

    signal(SIGCHLD, sigchld_handler);

    dpy = XOpenDisplay(NULL);
    if (!dpy) {
        fprintf(stderr, "nebula-wm: не удалось открыть дисплей X\n");
        return 1;
    }
    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);
    screen_w = DisplayWidth(dpy, screen);
    screen_h = DisplayHeight(dpy, screen);

    /* проверяем, что другой WM не запущен */
    XSetErrorHandler(xerror_startup);
    XSelectInput(dpy, root,
                 SubstructureRedirectMask | SubstructureNotifyMask |
                 PropertyChangeMask | KeyPressMask | ButtonPressMask);
    XSync(dpy, False);
    if (other_wm) {
        fprintf(stderr, "nebula-wm: уже запущен другой оконный менеджер\n");
        return 1;
    }
    XSetErrorHandler(xerror_ignore);

    XInternAtoms(dpy, (char **)atom_names, AtomCount, False, atoms);

    font = XLoadQueryFont(dpy,
        "-*-dejavu sans-medium-r-normal--14-*-*-*-*-*-*-*");
    if (!font)
        font = XLoadQueryFont(dpy, "-*-helvetica-medium-r-*--14-*");
    if (!font)
        font = XLoadQueryFont(dpy, "fixed");
    if (!font) {
        fprintf(stderr, "nebula-wm: нет ни одного шрифта X\n");
        return 1;
    }

    gc = XCreateGC(dpy, root, 0, NULL);
    XSetFont(dpy, gc, font->fid);
    XSetLineAttributes(dpy, gc, 2, LineSolid, CapRound, JoinRound);

    col_title_a  = get_color(COL_TITLE_ACTIVE);
    col_title_i  = get_color(COL_TITLE_INACTIVE);
    col_text_a   = get_color(COL_TEXT_ACTIVE);
    col_text_i   = get_color(COL_TEXT_INACTIVE);
    col_border_a = get_color(COL_BORDER_ACTIVE);
    col_border_i = get_color(COL_BORDER_INACTIVE);
    col_btn_close = get_color(COL_BTN_CLOSE);
    col_root     = get_color(COL_ROOT_BG);

    cur_normal = XCreateFontCursor(dpy, XC_left_ptr);
    cur_move   = XCreateFontCursor(dpy, XC_fleur);
    cur_resize = XCreateFontCursor(dpy, XC_bottom_right_corner);
    XDefineCursor(dpy, root, cur_normal);
    XSetWindowBackground(dpy, root, col_root);
    XClearWindow(dpy, root);

    setup_ewmh();
    setup_keys();
    scan_existing();
    update_client_list();
    XSync(dpy, False);

    while (running && !XNextEvent(dpy, &ev)) {
        switch (ev.type) {
        case MapRequest:
            manage(ev.xmaprequest.window, 0);
            break;
        case ConfigureRequest: {
            XConfigureRequestEvent *e = &ev.xconfigurerequest;
            Client *c = find_client(e->window);
            if (c) {
                int x = (e->value_mask & CWX) ? e->x : c->x;
                int y = (e->value_mask & CWY) ? e->y : c->y;
                int w = (e->value_mask & CWWidth) ? e->width : c->w;
                int h = (e->value_mask & CWHeight) ? e->height + TITLE_H : c->h;
                move_resize(c, x, y, w, h);
                redraw_frame(c);
            } else {
                XWindowChanges wc;
                wc.x = e->x; wc.y = e->y;
                wc.width = e->width; wc.height = e->height;
                wc.border_width = e->border_width;
                wc.sibling = e->above; wc.stack_mode = e->detail;
                XConfigureWindow(dpy, e->window, e->value_mask, &wc);
            }
            break;
        }
        case UnmapNotify: {
            Client *c = find_client(ev.xunmap.window);
            if (c) {
                if (c->ignore_unmaps > 0)
                    c->ignore_unmaps--;
                else
                    unmanage(c, 0);
            }
            break;
        }
        case DestroyNotify: {
            Client *c = find_client(ev.xdestroywindow.window);
            if (c)
                unmanage(c, 1);
            break;
        }
        case ButtonPress: {
            Client *c = find_by_frame(ev.xbutton.window);
            if (c) {
                handle_button_frame(c, &ev.xbutton);
            } else if ((c = find_client(ev.xbutton.window))) {
                if (ev.xbutton.state & Mod1Mask) {
                    begin_drag(c, ev.xbutton.button == Button3 ? 2 : 1,
                               ev.xbutton.x_root, ev.xbutton.y_root);
                    focus_client(c);
                } else {
                    /* клик по неактивному окну: фокус + пропуск клика в окно */
                    focus_client(c);
                    XAllowEvents(dpy, ReplayPointer, ev.xbutton.time);
                }
            }
            break;
        }
        case ButtonRelease:
            if (drag_client) {
                XUngrabPointer(dpy, CurrentTime);
                drag_client = NULL;
                drag_mode = 0;
            }
            break;
        case MotionNotify:
            handle_motion(&ev.xmotion);
            break;
        case KeyPress:
            handle_key(&ev.xkey);
            break;
        case Expose:
            if (ev.xexpose.count == 0) {
                Client *c = find_by_frame(ev.xexpose.window);
                if (c)
                    redraw_frame(c);
            }
            break;
        case PropertyNotify: {
            Client *c = find_client(ev.xproperty.window);
            if (c && (ev.xproperty.atom == XA_WM_NAME ||
                      ev.xproperty.atom == atoms[AtomNetWMName])) {
                fetch_title(c);
                redraw_frame(c);
            } else if (ev.xproperty.atom == atoms[AtomNetWMStrutPartial] ||
                       ev.xproperty.atom == atoms[AtomNetWMStrut]) {
                read_struts(ev.xproperty.window);
            }
            break;
        }
        case ClientMessage:
            handle_client_message(&ev.xclient);
            break;
        default:
            break;
        }
    }

    XFreeFont(dpy, font);
    XFreeGC(dpy, gc);
    XCloseDisplay(dpy);
    return 0;
}
