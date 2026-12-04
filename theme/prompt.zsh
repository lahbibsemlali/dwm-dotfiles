# The caps match each segment's background. The Git segment is optional.
autoload -Uz add-zsh-hook vcs_info
setopt prompt_subst
zstyle ':vcs_info:*' enable git
zstyle ':vcs_info:git:*' formats '%b'
zstyle ':vcs_info:git:*' actionformats '%b (%a)'
add-zsh-hook precmd vcs_info

_dwm_git_start=' %F{#292e42}%K{#292e42}%F{5}  %28>…>'
_dwm_git_end='%>> %k%F{#292e42}%f'

PROMPT='%F{4}%K{4}%F{#15161e}%B 󰉋 %32<…<%3~%<< %b%k%F{4}%f'
PROMPT+='${vcs_info_msg_0_:+${_dwm_git_start}${vcs_info_msg_0_//\%/%%}${_dwm_git_end}}'
PROMPT+=$'\n''%(?.%F{5}╰─❯.%F{9}╰─ %? ❯)%f '
