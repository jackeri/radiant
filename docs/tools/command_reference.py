#!/usr/bin/env python3
"""Writes docs/manual/commands.md, the list of all commands and shortcuts, from the editor's source:
command_reference.py (in radiant-imgui/). Run it after changing a menu, a command or a shortcut."""
import glob
import re

SOURCES = [f for f in sorted(glob.glob('radiant/*.cpp') + glob.glob('radiant/imgui/*.cpp'))
           if '_qt' not in f and f.split('/')[-1] not in (  # the Qt editor's own files
               'mainframe.cpp', 'camwidget.cpp', 'xywidget.cpp', 'texwidget.cpp', 'findtexturedialog.cpp', 'layerswindow.cpp')]

# functions that fill a menu made elsewhere
MENU_OF = {'Brush_constructMenu': 'Brush', 'Patch_constructMenu': 'Curve', 'Entity_constructMenu': 'Entity',
           'Filters_constructMenu': 'View > Filter', 'Grid_constructMenu': 'Grid', 'create_colours_menu': 'Misc',
           'TextureBrowser_constructViewMenu': 'Textures > View', 'TextureBrowser_constructTagsMenu': 'Textures > Tags'}
# menu items of the Qt editor or of other games than ET
SKIPPED = {('View', 'ToggleConsole'), ('View', 'ToggleTextures'), ('View > Orthographic', 'NextView', 'Center on Selected'),
           ('Entity', 'EntitiesKillConnect'), ('View > Filter', 'FilterVisportals')}
ORDER = ['File', 'Edit', 'View', 'Modify', 'Build', 'Grid', 'Misc', 'Entity', 'Brush', 'Curve', 'Help', 'Textures']


def read(path):
    return re.sub(r'(?m)^\s*//.*$', '', open(path, encoding='utf-8').read())


def commands():
    """name -> shortcut"""
    found, keys = {}, {}
    for path in SOURCES:
        # each registration reaches to the next one
        for part in re.split(r'Global(?:Commands|Toggles|KeyEvents)_insert\(', read(path))[1:]:
            if m := re.match(r'\s*"([^"]+)"', part):
                part = re.split(r'command_connect|KeyEvent_connect|add_filter_command|\n}\n', part)[0]
                key = re.search(r'Shortcut\( "([^"]+)" \)', part)
                found[m[1]] = key[1].replace('\\\\', '\\') if key else found.get(m[1], '')
        for m in re.finditer(r'GlobalShortcuts_insert\( "([^"]+)", Shortcut\( "([^"]+)" \)', read(path)):
            keys[m[1]] = m[2]
        # filters and commands whose names are constants
        for m in re.finditer(r'add_filter_command\( \w+, "([^"]+)"(?:, Shortcut\( "([^"]+)" \))?', read(path)):
            found[m[1]] = m[2] or ''
        for m in re.finditer(r'\{ "[^"]+", "[^"]+", "(DrawShape\w+)" \}|\{ "[^"]+", "(ViewLayout\w+)"', read(path)):
            found[m[1] or m[2]] = ''
        if m := re.search(r'c_command = "(\w+)".*Global\w+_insert\( c_command,.*?Shortcut\( "([^"]+)" \)', read(path), re.S):
            found[m[1]] = m[2]
    for name, key in keys.items():
        found[name] = found.get(name) or key
    for other in ('EntitiesKillConnect', 'FilterVisportals', 'TogglePreview'):  # other games, other editor
        found.pop(other, None)
    return found


def menu_items():
    """(menu path, label, command name) in the order of the source"""
    items = []
    for path in SOURCES:
        menus = {}
        for line in read(path).split('\n'):
            if m := re.match(r'(?:static )?void (\w+)\( ?Menu\* (\w+)', line):
                menus = {m[2]: MENU_OF.get(m[1], '')}
                if m[1] == 'Grid_constructMenu':  # made in a loop
                    items += [('Grid', 'Grid' + size, 'SetGrid' + size)
                              for size in re.findall(r'"SetGrid([0-9.]+)"', read(path))]
            elif m := re.search(r'(\w+)(?: =|\s=) (\w+)(?:->|\.)addMenu\( "([^"]+)"', line):
                parent = '' if m[2] == 'bar' else 'View' if m[2] == 'view' else menus.get(m[2], '')
                menus[m[1]] = (parent + ' > ' if parent else '') + m[3].replace('&', '')
            elif m := re.search(r'\{ "([^"]+)", "(ViewLayout\w+)"', line):
                items.append(('View > Layout', m[1], m[2]))
            elif m := re.search(r'create_(?:check_)?menu_item_with_mnemonic\( (\w+), "([^"]+)", "([^"]+)" \)', line):
                menu, label, name = menus.get(m[1], ''), m[2].replace('&', ''), m[3]
                if menu and (menu, name) not in SKIPPED and (menu, name, label) not in SKIPPED:
                    items.append((menu, label, name))
    return items


def table(rows, first):
    out = [f'| {first} | Keys | Command |', '|---|---|---|']
    return out + [f'| {label} | {"**" + key.replace("|", "") + "**" if key else ""} | `{name}` |' for label, key, name in rows]


def main():
    found, items = commands(), menu_items()
    out = ['# Commands and shortcuts', '',
           'All commands, by menu. **Edit > Shortcuts...** changes the keys and finds a command by its name or its keys;',
           '**Edit > Command Palette...** runs any of them. On a Mac, Ctrl is Cmd and Alt is Option, except in Ctrl+Tab.',
           '', 'This page is made from the source by `docs/tools/command_reference.py`: do not edit it.', '']
    missing = [name for _, _, name in items if name not in found]
    if missing:
        raise SystemExit('menu items without a command: ' + ', '.join(missing))
    top = lambda menu: menu.split(' > ')[0]
    for name in ORDER:
        rows = [((menu[len(name) + 3:] + ' > ' if menu != name else '') + label, found[command], command)
                for menu, label, command in items if top(menu) == name]
        if rows:
            out += ['## ' + ('Textures panel' if name == 'Textures' else name + ' menu'), ''] + table(rows, 'Menu item') + ['']
    shown = {name for _, _, name in items}
    rest = sorted((name, key) for name, key in found.items() if name not in shown)
    out += ['## In no menu', '', 'Buttons, camera keys and second keys of other commands.', '']
    out += table([(re.sub(r'(?<=[a-z0-9])(?=[A-Z])', ' ', name), key, name) for name, key in rest], 'Name')
    with open('docs/manual/commands.md', 'w', encoding='utf-8') as f:
        f.write('\n'.join(out) + '\n')
    print(len(items), 'menu items,', len(rest), 'other commands')


main()
