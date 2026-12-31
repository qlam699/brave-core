// Copyright (c) 2026 The Brave Authors. All rights reserved.
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import styled from 'styled-components'

const ACCENT = '#fb542b'

export const Surface = styled.main<{ $panning: boolean }>`
  position: relative;
  height: 100%;
  overflow: hidden;
  outline: none;
  user-select: none;
  touch-action: none;
  cursor: ${(p) => (p.$panning ? 'grabbing' : 'default')};
  color: var(--leo-color-text-primary);
  font: var(--leo-font-small-regular);
  background: linear-gradient(
    150deg,
    var(--leo-color-page-background) 40%,
    color-mix(in srgb, var(--leo-color-page-background) 90%, #7a6cf0),
    color-mix(in srgb, var(--leo-color-page-background) 92%, ${ACCENT})
  );
`

export const World = styled.div`
  position: absolute;
  left: 0;
  top: 0;
  transform-origin: 0 0;
`

export const Box = styled.div`
  position: absolute;
  left: 0;
  top: 0;
  display: flex;
  flex-direction: column;
`

export const Picture = styled.div<{ $selected: boolean; $active: boolean }>`
  position: relative;
  flex: 1;
  min-height: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  border-radius: 12px;
  background: var(--leo-color-container-background);
  box-shadow:
    0 1px 2px rgba(0, 0, 0, 0.08),
    0 10px 28px rgba(0, 0, 0, 0.12);
  outline: ${(p) =>
    p.$selected
      ? `2px solid ${ACCENT}`
      : p.$active
        ? `1px solid ${ACCENT}`
        : '1px solid var(--leo-color-divider-subtle)'};

  > img.shot {
    position: absolute;
    inset: 0;
    width: 100%;
    height: 100%;
    object-fit: cover;
    object-position: top;
    border-radius: inherit;
  }

  > img.icon {
    width: 48px;
    height: 48px;
  }
`

export const Sheet = styled.div`
  position: absolute;
  inset: 0 0 32px 0;
  border-radius: 12px;
  background: var(--leo-color-container-background);
  outline: 1px solid var(--leo-color-divider-subtle);
  box-shadow: 0 4px 12px rgba(0, 0, 0, 0.08);
`

export const Caption = styled.div`
  height: 32px;
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  padding: 0 8px;

  img {
    width: 16px;
    height: 16px;
  }

  span {
    overflow: hidden;
    white-space: nowrap;
    text-overflow: ellipsis;
  }
`

export const Header = styled.div<{ $selected: boolean }>`
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  border-radius: 999px;
  background: var(--leo-color-container-background);
  outline: ${(p) =>
    p.$selected
      ? `2px solid ${ACCENT}`
      : '1px solid var(--leo-color-divider-subtle)'};
`

export const Close = styled.button`
  position: absolute;
  top: 8px;
  right: 8px;
  width: 22px;
  height: 22px;
  padding: 0;
  border: none;
  border-radius: 50%;
  background: var(--leo-color-container-background);
  box-shadow: 0 1px 4px rgba(0, 0, 0, 0.25);
  color: var(--leo-color-text-primary);
  line-height: 22px;
  opacity: 0;

  [data-key]:hover &,
  &:focus-visible {
    opacity: 1;
  }
`

export const Band = styled.div`
  position: absolute;
  border: 1px solid var(--leo-color-primary-40);
  background: color-mix(in srgb, var(--leo-color-primary-40) 16%, transparent);
  pointer-events: none;
`

export const Controls = styled.div`
  position: absolute;
  right: 16px;
  bottom: 16px;
  display: flex;
  gap: 8px;

  button {
    padding: 8px 16px;
    border: 1px solid var(--leo-color-divider-subtle);
    border-radius: 999px;
    background: var(--leo-color-container-background);
    color: var(--leo-color-text-primary);
    font: var(--leo-font-small-semibold);
    box-shadow: 0 4px 12px rgba(0, 0, 0, 0.1);
  }
`

// In the order of tab_groups::TabGroupColorId.
const GROUP_COLORS = [
  '#5f6368',
  '#1a73e8',
  '#d93025',
  '#f9ab00',
  '#188038',
  '#d01884',
  '#a142f4',
  '#007b83',
  '#fa903e',
]

export const Dot = styled.i<{ $color: number }>`
  flex: none;
  width: 10px;
  height: 10px;
  border-radius: 50%;
  background: ${(p) => GROUP_COLORS[p.$color] ?? GROUP_COLORS[0]};
`

export const NameField = styled.input`
  min-width: 0;
  width: 180px;
  padding: 2px 8px;
  border: 1px solid ${ACCENT};
  border-radius: 6px;
  background: var(--leo-color-container-background);
  color: var(--leo-color-text-primary);
  font: inherit;
  outline: none;
`
