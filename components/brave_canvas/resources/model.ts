// Copyright (c) 2026 The Brave Authors. All rights reserved.
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Canvas geometry. "World" coordinates are the canvas plane; "view"
// coordinates are pixels of the page. The sizes match canvas_model.h.

import type {
  State,
  Card,
} from 'gen/brave/components/brave_canvas/common/brave_canvas.mojom-webui.js'

export const CARD = { width: 320, height: 212 }
export const GAP = 32
export const HEADER_HEIGHT = 28
const STACK_COLUMNS = 3
const MIN_ZOOM = 0.1
const MAX_ZOOM = 2

export interface Point {
  x: number
  y: number
}

export interface Rect extends Point {
  width: number
  height: number
}

export interface View {
  panX: number
  panY: number
  zoom: number
}

export interface Item extends Rect {
  key: string
  type: 'tab' | 'stack' | 'header'
  // The tab of a card; for a stack, its first member.
  card: Card
  stackId: string
  stackSize: number
}

// The key under which an item moves: a stack moves as one.
export const moveKey = (item: Item) =>
  item.stackId ? `s${item.stackId}` : item.key

export function layOut(state: State, expanded: Set<string>): Item[] {
  const items: Item[] = []
  // Expanded stacks lie over the other cards.
  const onTop: Item[] = []
  const seen = new Set<string>()
  for (const card of state.cards) {
    if (!card.stackId) {
      items.push({
        key: `t${card.id}`,
        type: 'tab',
        card,
        stackId: '',
        stackSize: 0,
        x: card.x,
        y: card.y,
        ...CARD,
      })
      continue
    }
    if (seen.has(card.stackId)) {
      continue
    }
    seen.add(card.stackId)
    const stack = state.stacks.find((s) => s.id === card.stackId)
    if (!stack) {
      continue
    }
    const members = state.cards.filter((c) => c.stackId === card.stackId)
    const base = { stackId: stack.id, stackSize: members.length }
    if (!expanded.has(stack.id)) {
      items.push({
        key: `s${stack.id}`,
        type: 'stack',
        card,
        ...base,
        x: stack.x,
        y: stack.y,
        ...CARD,
      })
      continue
    }
    onTop.push({
      key: `s${stack.id}`,
      type: 'header',
      card,
      ...base,
      x: stack.x,
      y: stack.y,
      width: CARD.width,
      height: HEADER_HEIGHT,
    })
    members.forEach((member, i) => {
      onTop.push({
        key: `t${member.id}`,
        type: 'tab',
        card: member,
        ...base,
        x: stack.x + (i % STACK_COLUMNS) * (CARD.width + GAP),
        y:
          stack.y
          + HEADER_HEIGHT
          + GAP / 2
          + Math.floor(i / STACK_COLUMNS) * (CARD.height + GAP),
        ...CARD,
      })
    })
  }
  return items.concat(onTop)
}

// Multiplies the zoom, keeping what is under `point` in place.
export function zoomAt(view: View, point: Point, factor: number): View {
  const zoom = Math.min(MAX_ZOOM, Math.max(MIN_ZOOM, view.zoom * factor))
  const scale = zoom / view.zoom
  return {
    zoom,
    panX: point.x - (point.x - view.panX) * scale,
    panY: point.y - (point.y - view.panY) * scale,
  }
}

// Centres all of `items`, zooming out as far as needed but never past 100%.
export function showAll(items: Rect[], width: number, height: number): View {
  if (!items.length) {
    return { panX: GAP, panY: GAP, zoom: 1 }
  }
  const left = Math.min(...items.map((r) => r.x))
  const top = Math.min(...items.map((r) => r.y))
  const right = Math.max(...items.map((r) => r.x + r.width))
  const bottom = Math.max(...items.map((r) => r.y + r.height))
  const zoom = Math.max(
    MIN_ZOOM,
    Math.min(
      1,
      (width - 2 * GAP) / (right - left),
      (height - 2 * GAP) / (bottom - top),
    ),
  )
  return {
    zoom,
    panX: width / 2 - ((left + right) / 2) * zoom,
    panY: height / 2 - ((top + bottom) / 2) * zoom,
  }
}

// Puts the cards and stacks in rows, in the order they are read now, as many to
// a row as keeps the grid about the shape of the window.
export function tidy(state: State, width: number, height: number) {
  const items = [
    ...state.cards.filter((c) => !c.stackId),
    ...state.stacks,
  ].sort((a, b) => a.y - b.y || a.x - b.x)
  // Room above a card for the sheets drawn behind a stack.
  const cell = { width: CARD.width + GAP, height: CARD.height + GAP }
  const columns = Math.max(
    1,
    Math.round(
      Math.sqrt(items.length * (width / height) * (cell.height / cell.width)),
    ),
  )
  const places = new Map(
    items.map((item, i) => [
      item.id,
      {
        x: (i % columns) * cell.width,
        y: Math.floor(i / columns) * cell.height,
      },
    ]),
  )
  return {
    ...state,
    cards: state.cards.map((c) => ({ ...c, ...places.get(c.id) })),
    stacks: state.stacks.map((s) => ({ ...s, ...places.get(s.id) })),
  }
}
