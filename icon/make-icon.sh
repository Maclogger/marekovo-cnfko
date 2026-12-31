#!/usr/bin/env bash
# Draws icon.ico: the CNF wrench, half in light and half in dark mode. Needs rsvg-convert and ImageMagick.
set -euo pipefail
cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
wrench='M84 28H104V62L128 86L152 62V28H172Q180 28 180 36V84L148 116V180H156Q166 180 166 190V222Q166 232 156 232H100Q90 232 90 222V190Q90 180 100 180H108V116L76 84V36Q76 28 84 28ZM128 194A12 12 0 1 0 128 218A12 12 0 1 0 128 194Z'

draw() {
  local size=$1 border=$((256 / $1 > 7 ? 256 / $1 : 7))  # at least one whole pixel
  local tile="x=\"$((border / 2 + 1))\" y=\"$((border / 2 + 1))\" width=\"$((254 - border))\" height=\"$((254 - border))\" rx=\"54\""
  cat > "$work/icon.svg" <<SVG
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">
  <clipPath id="light"><path d="M0 0H256L0 256Z"/></clipPath>
  <clipPath id="dark"><path d="M256 0V256H0Z"/></clipPath>
  <g clip-path="url(#light)">
    <rect $tile fill="#f1f2f4" stroke="#1d1f26" stroke-width="$border"/>
    <path d="$wrench" fill="#1d1f26" fill-rule="evenodd" transform="translate(12.8 11) scale(.9)"/>
  </g>
  <g clip-path="url(#dark)">
    <rect $tile fill="#1d1f26" stroke="#ffffff" stroke-width="$border"/>
    <path d="$wrench" fill="#ffc83d" fill-rule="evenodd" transform="translate(12.8 11) scale(.9)"/>
  </g>
</svg>
SVG
  rsvg-convert -w "$size" -h "$size" "$work/icon.svg" -o "$work/$size.png"
}

sizes=(256 64 48 40 32 24 20 16)
for size in "${sizes[@]}"; do draw "$size"; done
magick $(printf "$work/%s.png " "${sizes[@]}") icon.ico
