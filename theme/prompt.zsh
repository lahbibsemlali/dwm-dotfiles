# ANSI colors follow the terminal palette. vcs_info reads Git branch and operation state.
autoload -Uz add-zsh-hook vcs_info
setopt prompt_subst
zstyle ':vcs_info:*' enable git
zstyle ':vcs_info:git:*' formats '%b'
zstyle ':vcs_info:git:*' actionformats '%b (%a)'
add-zsh-hook precmd vcs_info

PROMPT='%F{6}%B%3~%b%f%F{7}${vcs_info_msg_0_:+  }${vcs_info_msg_0_//\%/%%}%f'
PROMPT+=$'\n''%(?..%F{9}%?%f )%(?.%F{6}.%F{9})❯%f '
