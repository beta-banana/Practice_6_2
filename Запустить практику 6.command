#!/bin/zsh
set -eu
cd "${0:A:h}"
if [[ -d 'Практика 6.app' ]]; then
    open 'Практика 6.app'
elif [[ -d build/GroundStation.app ]]; then
    open build/GroundStation.app
else
    print 'Сначала запустите «Собрать и проверить.command».'
    read -r '?Нажмите Enter для выхода.'
fi
