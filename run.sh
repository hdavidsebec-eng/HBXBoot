#!/usr/bin/env bash

cd "$(dirname "$0")" || exit 1

args=()

if [[ -n "$1" ]]; then
    if [[ ! -f "$1" ]]; then
        echo "ISO file not found"
        exit 1
    fi

    args+=(-cdrom "$1")
fi
accel=(-accel tcg)

if [[ -r /dev/kvm && -w /dev/kvm ]]; then
    echo "KVM acceleration enabled"
    accel=(-enable-kvm -cpu host)
else
    echo "Using software emulation"
fi
qemu-system-x86_64 \
    "${accel[@]}" \
    -smp 4 \
    -machine q35 \
    -m 4096 \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
    -drive if=pflash,format=raw,file=vm/OVMF_VARS.fd \
    -drive format=raw,file=fat:rw:vm/esp \
    -net none \
    "${args[@]}"