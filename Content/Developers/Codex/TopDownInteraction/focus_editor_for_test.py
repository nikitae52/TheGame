"""Bring the existing editor window to the front for tests of focus-sensitive UI."""
import ctypes,os
u=ctypes.windll.user32
u.GetWindowLongW.argtypes=[ctypes.c_void_p,ctypes.c_int]
u.SetForegroundWindow.argtypes=[ctypes.c_void_p]
u.IsWindowVisible.argtypes=[ctypes.c_void_p]
u.GetWindowThreadProcessId.argtypes=[ctypes.c_void_p,ctypes.POINTER(ctypes.c_ulong)]
u.GetWindowTextW.argtypes=[ctypes.c_void_p,ctypes.c_wchar_p,ctypes.c_int]
_test_windows=[]
@ctypes.WINFUNCTYPE(ctypes.c_bool,ctypes.c_void_p,ctypes.c_void_p)
def _test_find_window(hwnd,param):
    pid=ctypes.c_ulong()
    u.GetWindowThreadProcessId(hwnd,ctypes.byref(pid))
    if pid.value==os.getpid():
        title=ctypes.create_unicode_buffer(512)
        u.GetWindowTextW(hwnd,title,512)
        if 'TheGame' in title.value and not (u.GetWindowLongW(hwnd,-20)&0x80):
            _test_windows.append(hwnd)
    return True
u.EnumWindows(_test_find_window,0)
assert _test_windows
u.GetForegroundWindow.restype=ctypes.c_void_p
u.ShowWindow.argtypes=[ctypes.c_void_p,ctypes.c_int]
target=_test_windows[0]
u.ShowWindow(target,9)
foreground=u.GetForegroundWindow()
foreground_thread=u.GetWindowThreadProcessId(foreground,None)
editor_thread=ctypes.windll.kernel32.GetCurrentThreadId()
attached=foreground_thread!=editor_thread and bool(u.AttachThreadInput(editor_thread,foreground_thread,True))
try:
    focused=bool(u.SetForegroundWindow(target))
    print('Focus editor for PIE checks:',focused)
finally:
    if attached:u.AttachThreadInput(editor_thread,foreground_thread,False)
