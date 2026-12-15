_belhavenblade_complete() {
  local commands="serve doctor adapters run approve report workflow integrate inventory version help"
  local options="--adapters --data-dir --scope --transport --runtime --wsl-distro --container-image --bind --port --host --config --url --format --output --target --params --approval-id --query --category --file --probe-models --available-only --dry-run --help"
  if [[ ${COMP_CWORD} -eq 1 ]]; then
    COMPREPLY=( $(compgen -W "$commands" -- "${COMP_WORDS[COMP_CWORD]}") )
  else
    COMPREPLY=( $(compgen -W "$options" -- "${COMP_WORDS[COMP_CWORD]}") )
  fi
}
complete -F _belhavenblade_complete belhavenblade
