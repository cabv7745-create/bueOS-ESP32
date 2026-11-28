"""Original Android 3.0-inspired styling; no claimed AOSP assets."""
from tkinter import ttk

def apply(root):
    root.configure(bg='#101820')
    root.option_add('*Font', ('DejaVu Sans', 10))
    for widget, options in {
        'Frame': {'background':'#101820'},
        'Label': {'background':'#101820','foreground':'#d9edf5'},
        'Entry': {'background':'#243440','foreground':'#ffffff','insertBackground':'#33b5e5'},
        'Listbox': {'background':'#182630','foreground':'#ffffff','selectBackground':'#167a9c'},
        'Menu': {'background':'#182630','foreground':'#ffffff'},
    }.items():
        for key,value in options.items(): root.option_add('*'+widget+'.'+key,value)
    style=ttk.Style(root);style.theme_use('clam')
    style.configure('.',background='#101820',foreground='#d9edf5')
    style.configure('TButton',background='#243c49',foreground='#ffffff',padding=(12,8),borderwidth=1)
    style.map('TButton',background=[('active','#167a9c'),('pressed','#33b5e5')])
    style.configure('TEntry',fieldbackground='#243440',foreground='white',insertcolor='white')
    style.configure('TNotebook.Tab',padding=(16,8))
