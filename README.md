# trashbhuwan

## Introduction:
CLI application for managing recycle bin. its cross-platform, supports Windows & Linux

## Demo



https://github.com/user-attachments/assets/21d3679d-0662-4133-9a60-ac1183f1f45a



## Why?
I'm a termit (terminal+hermit), i mostly time spend in terminal and leaving terminal is too painful for me, mostly when i just need to put some files in recycle bin.
and the verity is i usually don't delete files bcz there is always a certainty of "what if the file i just deleted is might be needed after sometimes!" that's
why i created this cli application, which solves the problem of putting and restoring file from recycle bin.

I know there are multiple tools already created for this purpose, but they are written in python/javaScript & they aren't cross platform, which doesn't seem okay to me!!

## Installation 

For linux:
```bash
curl -sSL https://raw.githubusercontent.com/tribhuwan-kumar/trashbhuwan/refs/heads/main/install.sh | sh
```

On windows:
```ps1
Invoke-Expression (New-Object Net.WebClient).DownloadString('https://raw.githubusercontent.com/tribhuwan-kumar/trashbhuwan/refs/heads/main/install.ps1')
```

Options:

    trashbhuwan --help                                      : Show help
    trashbhuwan --empty                                     : Empty the recycle bin
    trashbhuwan --list                                      : List all files of recycle bin with disk usage
    trashbhuwan --put [file/directory]                      : Put files in recycle bin
    trashbhuwan --restore [file/directory]                  : Restore a file from recycle bin
    trashbhuwan --restore-destination [file/directory]      : Restore a file or directory to specified destination
    trashbhuwan --delete [file/directory]                   : Delete files from recycle bin, permanently!

Pass multiple files separating by double quotes or single quotes.

## Integrations:
<details>
<summary>

### [`lf`](https://github.com/gokcehan/lf) terminal file manager:
</summary>

###### Use this functions & mapping to intergrate `trashbhuwan` with `lf`:

```bash
# for putting a file in recycle bin
cmd trash ${{
  files=$(printf "$fx" | tr '\n' ';')
  while [ "$files" ]; do
    file=${files%%;*}
    trashbhuwan -p "$(basename "$file")" 
    if [ "$files" = "$file" ]; then
      files=''
    else
      files="${files#*;}"
    fi
  done
}}

# for restoring a file from recycle bin
cmd restore_trash ${{
  files=$(printf "$fx" | tr '\n' ';')
  while [ "$files" ]; do
    file=${files%%;*}
    trashbhuwan -r "$(basename "$file")" 
    if [ "$files" = "$file" ]; then
      files=''
    else
      files="${files#*;}"
    fi
  done 
}}

# mappings
map D trash
map d restore_trash

# only for linux
map gt cd ~/.local/share/Trash/files
```

</details>

<details>
<summary>

### [`neo-tree.nvim`](https://github.com/nvim-neo-tree/neo-tree.nvim) neovim file manager:
</summary>

Use my fork of [`neo-tree.nvim`](https://github.com/tribhuwan-kumar/neo-tree.nvim) with `trashbhuwan` integration [`tribhuwan-kumar/neo-tree.nvim`](https://github.com/tribhuwan-kumar/neo-tree.nvim). it'll help you managing recycle bin directly from neovim.

</details>


## Architecture

##### Windows
It uses the native api of windows so it'll work same as the windows file explorer of windows<br>

---

##### Linux
On linux, it manages trashcan same as the dolphin file manager. 
It Stores trashed files at `~/.local/share/Trash` for "$HOME" and for moutned drives it creates `.Trash-<uid>` at the root of mounted location and stores
trashed file and their informations. 

If you're trashing a file by `sudo` that can be only listed and restored by `sudo`. User and root have their distinct trashcans.



For more information see:
```bash
trashbhuwan --help
```

