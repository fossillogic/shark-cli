subdir('fossil')

app_lib = static_library('shark-code',
    files(
        # main logic source
        'app.c', 'magic.c', 'tui.c',
    
        # command logic source
        'archive.c', 'copy.c', 'create.c', 'delete.c',
        'deque.c', 'help.c', 'merge.c',
        'move.c', 'remove.c', 'rename.c', 'rewrite.c', 'search.c',
        'show.c', 'split.c', 'swap.c', 'undo.c'
    ),
    install: true,
    dependencies: [code_deps],
    include_directories: dir)

app_dep = declare_dependency(
    link_with: [app_lib],
    dependencies: [code_deps],
    include_directories: dir)

# This is the main executable for the app
executable('shark', 'main.c', install: true, dependencies: [app_dep], include_directories: dir)
