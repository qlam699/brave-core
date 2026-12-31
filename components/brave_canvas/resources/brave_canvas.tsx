// Copyright (c) 2026 The Brave Authors. All rights reserved.
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import * as React from 'react'
import { createRoot } from 'react-dom/client'
import { getLocale } from '$web-common/locale'
import StyledComponentsProvider from '$web-common/StyledComponentsProvider'
import * as mojom from 'gen/brave/components/brave_canvas/common/brave_canvas.mojom-webui.js'
import {
  Item,
  Point,
  Rect,
  View,
  layOut,
  moveKey,
  showAll,
  tidy,
  zoomAt,
} from './model'
import * as S from './style'

const DRAG_THRESHOLD = 4
const WHEEL_ZOOM_STEP = 1.1
const SAVE_DELAY = 150

const handler = new mojom.PageHandlerRemote()
const router = new mojom.PageCallbackRouter()
mojom.PageHandlerFactory.getRemote().createPageHandler(
  router.$.bindNewPipeAndPassRemote(),
  handler.$.bindNewPipeAndPassReceiver(),
)

interface Gesture {
  type: 'pan' | 'move' | 'band' | 'close'
  start: Point
  last: Point
  dragged: boolean
  key: string
  // For a band: what was selected before it.
  before: Set<string>
}

interface Move {
  keys: Set<string>
  dx: number
  dy: number
}

const itemKeyAt = (target: EventTarget | null) =>
  (target as Element | null)?.closest('[data-key]')?.getAttribute('data-key')
  ?? ''

// Card images, fetched again only when the page they show has changed.
function useImages(state: mojom.State | undefined) {
  const [images, setImages] = React.useState(new Map<number, string>())
  const versions = React.useRef(new Map<number, number>())
  React.useEffect(() => {
    for (const card of state?.cards ?? []) {
      if (
        !card.imageVersion
        || versions.current.get(card.id) === card.imageVersion
      ) {
        continue
      }
      versions.current.set(card.id, card.imageVersion)
      handler.getImage(card.id).then(({ dataUrl }) => {
        setImages((old) => new Map(old).set(card.id, dataUrl))
      })
    }
  }, [state])
  return images
}

function Canvas() {
  const [state, setState] = React.useState<mojom.State>()
  const [view, setView] = React.useState<View>({ panX: 32, panY: 32, zoom: 1 })
  const [selection, setSelection] = React.useState(new Set<string>())
  const [expanded, setExpanded] = React.useState(new Set<string>())
  const [move, setMove] = React.useState<Move>()
  const [band, setBand] = React.useState<Rect>()
  const [panning, setPanning] = React.useState(false)
  // The stack whose name is being typed.
  const [renaming, setRenaming] = React.useState('')
  const images = useImages(state)
  const surface = React.useRef<HTMLElement>(null)
  const gesture = React.useRef<Gesture | undefined>(undefined)
  const spaceDown = React.useRef(false)
  // Set while the browser has not been told of the latest viewport.
  const saveTimer = React.useRef(0)

  const items = state ? layOut(state, expanded) : []
  // Event listeners read what was rendered last.
  const latest = React.useRef({ state, items, view, selection })
  latest.current = { state, items, view, selection }

  const changeView = (next: View, save: boolean) => {
    latest.current.view = next
    setView(next)
    if (!save) {
      return
    }
    window.clearTimeout(saveTimer.current)
    saveTimer.current = window.setTimeout(() => {
      saveTimer.current = 0
      handler.setViewport(next)
    }, SAVE_DELAY)
  }

  React.useEffect(() => {
    const apply = (next: mojom.State) => {
      setState(next)
      if (!saveTimer.current && gesture.current?.type !== 'pan') {
        setView(next.viewport)
      }
    }
    const id = router.onStateChanged.addListener(apply)
    const refresh = () => handler.getState().then((r) => apply(r.state))
    refresh()
    document.addEventListener('visibilitychange', refresh)
    return () => {
      router.removeListener(id)
      document.removeEventListener('visibilitychange', refresh)
    }
  }, [])

  const local = (e: MouseEvent | React.MouseEvent): Point => {
    const box = surface.current!.getBoundingClientRect()
    return { x: e.clientX - box.left, y: e.clientY - box.top }
  }

  React.useEffect(() => {
    const ids = [
      router.onToggleStack.addListener((id: string) => {
        setExpanded((old) => {
          const next = new Set(old)
          next.delete(id) || next.add(id)
          return next
        })
        setSelection(new Set())
      }),
      router.onRenameStack.addListener((id: string) => setRenaming(id)),
      router.onTidy.addListener(() => {
        const { state } = latest.current
        if (!state) {
          return
        }
        const box = surface.current!.getBoundingClientRect()
        const next = tidy(state, box.width, box.height)
        handler.moveCards(
          next.cards
            .filter((c) => !c.stackId)
            .map(({ id, x, y }) => ({ id, x, y })),
          next.stacks.map(({ id, x, y }) => ({ id, x, y })),
        )
        setState(next)
        latest.current.state = next
        changeView(
          showAll(layOut(next, new Set()), box.width, box.height),
          true,
        )
      }),
    ]
    return () => ids.forEach((id) => router.removeListener(id))
  }, [])

  const openMenu = (e: MouseEvent) => {
    const { items, selection, state } = latest.current
    if (!state || state.previewShown) {
      return
    }
    // The menu key has no pointer, so the menu goes to the selected card.
    const target = e.target as Element
    const key =
      itemKeyAt(target) || (e.button === 2 ? '' : ([...selection][0] ?? ''))
    const item = items.find((i) => i.key === key)
    let ids: number[] = []
    let stackId = ''
    if (item && item.type !== 'tab') {
      stackId = item.stackId
    } else if (item) {
      const keys = selection.has(item.key) ? selection : new Set([item.key])
      // The clicked tab first: a new tab joins its group.
      const rest = items.filter(
        (i) => i.type === 'tab' && i !== item && keys.has(i.key),
      )
      ids = [item, ...rest].map((i) => i.card.id)
    }
    const next = item
      ? selection.has(item.key)
        ? selection
        : new Set([item.key])
      : new Set<string>()
    latest.current.selection = next
    setSelection(next)
    const box = target.getBoundingClientRect()
    const atPointer = e.clientX || e.clientY
    handler.showContextMenu(
      ids,
      stackId,
      item?.type === 'header',
      atPointer ? e.clientX : box.left + box.width / 2,
      atPointer ? e.clientY : box.top + box.height / 2,
    )
  }

  const rename = (id: string, name: string) => {
    setRenaming('')
    if (name !== latest.current.state?.stacks.find((s) => s.id === id)?.title) {
      handler.renameStack(id, name)
    }
    surface.current!.focus()
  }

  const activate = (item: Item) => {
    if (item.type === 'tab') {
      handler.openCard(item.card.id)
      return
    }
    setExpanded((old) => {
      const next = new Set(old)
      item.type === 'stack' ? next.add(item.stackId) : next.delete(item.stackId)
      return next
    })
    setSelection(new Set())
  }

  const onMouseDown = (e: React.MouseEvent) => {
    const { items, selection, state } = latest.current
    if (state?.previewShown || (e.button !== 0 && e.button !== 1)) {
      return
    }
    // No text selection or autoscroll.
    e.preventDefault()
    surface.current!.focus()
    const point = local(e)
    const item = items.find((i) => i.key === itemKeyAt(e.target))
    const onClose = !!(e.target as Element).closest('[data-close]')
    const start = (type: Gesture['type'], before = new Set<string>()) => {
      gesture.current = {
        type,
        start: point,
        last: point,
        dragged: false,
        key: item?.key ?? '',
        before,
      }
    }
    if (e.button === 1) {
      start(item ? 'close' : 'pan')
    } else if (spaceDown.current) {
      start('pan')
    } else if (!item) {
      const before = e.ctrlKey ? selection : new Set<string>()
      setSelection(before)
      start('band', before)
    } else if (onClose) {
      start('close')
    } else if (e.detail === 2 && item.type === 'tab') {
      activate(item)
    } else if (e.ctrlKey) {
      const next = new Set(selection)
      next.delete(item.key) || next.add(item.key)
      setSelection(next)
    } else {
      if (!selection.has(item.key)) {
        const next = new Set([item.key])
        latest.current.selection = next
        setSelection(next)
      }
      start('move')
    }
  }

  React.useEffect(() => {
    // The offset a move has in world coordinates, and what it applies to.
    const moveFor = (g: Gesture, point: Point): Move => {
      const { items, selection, view } = latest.current
      return {
        keys: new Set(items.filter((i) => selection.has(i.key)).map(moveKey)),
        dx: (point.x - g.start.x) / view.zoom,
        dy: (point.y - g.start.y) / view.zoom,
      }
    }

    const onMouseMove = (e: MouseEvent) => {
      const g = gesture.current
      if (!g) {
        return
      }
      const point = local(e)
      if (
        !g.dragged
        && Math.abs(point.x - g.start.x) < DRAG_THRESHOLD
        && Math.abs(point.y - g.start.y) < DRAG_THRESHOLD
      ) {
        return
      }
      g.dragged = true
      // A middle press on a card that turns into a drag pans instead.
      if (g.type === 'close' && e.buttons & 4) {
        g.type = 'pan'
      }
      const { view, items } = latest.current
      if (g.type === 'pan') {
        setPanning(true)
        changeView(
          {
            zoom: view.zoom,
            panX: view.panX + point.x - g.last.x,
            panY: view.panY + point.y - g.last.y,
          },
          false,
        )
      } else if (g.type === 'move') {
        setMove(moveFor(g, point))
      } else if (g.type === 'band') {
        const rect = {
          x: Math.min(g.start.x, point.x),
          y: Math.min(g.start.y, point.y),
          width: Math.abs(point.x - g.start.x),
          height: Math.abs(point.y - g.start.y),
        }
        setBand(rect)
        const next = new Set(g.before)
        for (const i of items) {
          const x = view.panX + i.x * view.zoom
          const y = view.panY + i.y * view.zoom
          if (
            x < rect.x + rect.width
            && x + i.width * view.zoom > rect.x
            && y < rect.y + rect.height
            && y + i.height * view.zoom > rect.y
          ) {
            next.add(i.key)
          }
        }
        setSelection(next)
      }
      g.last = point
    }

    const onMouseUp = (e: MouseEvent) => {
      const g = gesture.current
      if (!g) {
        return
      }
      gesture.current = undefined
      setBand(undefined)
      setPanning(false)
      const { items, view, state } = latest.current
      if (g.dragged) {
        if (g.type === 'pan') {
          changeView(view, true)
        } else if (g.type === 'move' && state) {
          const { keys, dx, dy } = moveFor(g, local(e))
          const moved = <T extends Point>(t: T) => ({
            ...t,
            x: t.x + dx,
            y: t.y + dy,
          })
          const cards = state.cards
            .filter((c) => !c.stackId && keys.has(`t${c.id}`))
            .map(moved)
          const stacks = state.stacks
            .filter((s) => keys.has(`s${s.id}`))
            .map(moved)
          handler.moveCards(
            cards.map(({ id, x, y }) => ({ id, x, y })),
            stacks.map(({ id, x, y }) => ({ id, x, y })),
          )
          // Shown at once; the browser does not send the state back.
          setState({
            ...state,
            cards: state.cards.map(
              (c) => cards.find((m) => m.id === c.id) ?? c,
            ),
            stacks: state.stacks.map(
              (s) => stacks.find((m) => m.id === s.id) ?? s,
            ),
          })
          setMove(undefined)
        }
        return
      }
      const item = items.find((i) => i.key === itemKeyAt(e.target))
      if (!item || item.key !== g.key) {
        return
      }
      if (g.type === 'close') {
        const onClose = !!(e.target as Element).closest('[data-close]')
        if (item.type === 'tab' && (e.button === 1 || onClose)) {
          handler.closeTab(item.card.id)
        }
      } else if (g.type === 'move' && item.type !== 'tab') {
        activate(item)
      }
    }

    const onWheel = (e: WheelEvent) => {
      e.preventDefault()
      const { view, state } = latest.current
      if (state?.previewShown) {
        return
      }
      if (e.ctrlKey) {
        // A wheel notch is 100 units; a touchpad pinch sends small ones.
        const factor =
          Math.abs(e.deltaY) < 50
            ? Math.exp(-e.deltaY / 100)
            : Math.pow(WHEEL_ZOOM_STEP, -e.deltaY / 100)
        changeView(zoomAt(view, local(e), factor), true)
      } else {
        changeView(
          {
            zoom: view.zoom,
            panX: view.panX - e.deltaX,
            panY: view.panY - e.deltaY,
          },
          true,
        )
      }
    }

    const onKeyDown = (e: KeyboardEvent) => {
      const { items, selection, state } = latest.current
      // Typing a name is not a command to the canvas.
      if (state?.previewShown || e.target instanceof HTMLInputElement) {
        return
      }
      if (e.code === 'Space') {
        spaceDown.current = true
        e.preventDefault()
      } else if (e.key === 'Escape' && selection.size) {
        setSelection(new Set())
        e.preventDefault()
      } else if (
        e.key === 'Enter'
        && !(e.target instanceof HTMLButtonElement)
      ) {
        // The only selected card, or else the active tab's.
        const item = items.find((i) =>
          selection.size === 1
            ? selection.has(i.key)
            : i.type === 'tab' && i.card.active,
        )
        if (item) {
          activate(item)
          e.preventDefault()
        }
      }
    }
    const onKeyUp = (e: KeyboardEvent) => {
      if (e.code === 'Space') {
        spaceDown.current = false
      }
    }
    const onBlur = () => {
      spaceDown.current = false
    }
    const onContextMenu = (e: MouseEvent) => {
      // The name field keeps the text menu of the browser.
      if (e.target instanceof HTMLInputElement) {
        return
      }
      e.preventDefault()
      openMenu(e)
    }

    const element = surface.current!
    element.addEventListener('wheel', onWheel, { passive: false })
    window.addEventListener('mousemove', onMouseMove)
    window.addEventListener('mouseup', onMouseUp)
    window.addEventListener('keydown', onKeyDown)
    window.addEventListener('keyup', onKeyUp)
    window.addEventListener('blur', onBlur)
    window.addEventListener('contextmenu', onContextMenu)
    return () => {
      element.removeEventListener('wheel', onWheel)
      window.removeEventListener('mousemove', onMouseMove)
      window.removeEventListener('mouseup', onMouseUp)
      window.removeEventListener('keydown', onKeyDown)
      window.removeEventListener('keyup', onKeyUp)
      window.removeEventListener('blur', onBlur)
      window.removeEventListener('contextmenu', onContextMenu)
    }
  }, [])

  const title = (item: Item) => {
    if (!item.stackId || item.type === 'tab') {
      return item.card.title
    }
    const name = state!.stacks.find((s) => s.id === item.stackId)?.title
    return `${name || getLocale('untitledStack')} (${item.stackSize})`
  }

  const label = (item: Item) => {
    const stack =
      item.type !== 'tab'
        ? state!.stacks.find((s) => s.id === item.stackId)
        : undefined
    if (!stack) {
      return <span>{title(item)}</span>
    }
    return (
      <>
        <S.Dot $color={stack.color} />
        {renaming === stack.id ? (
          <S.NameField
            autoFocus
            aria-label={getLocale('groupName')}
            defaultValue={stack.title}
            onFocus={(e) => e.currentTarget.select()}
            onMouseDown={(e) => e.stopPropagation()}
            onBlur={(e) => rename(stack.id, e.currentTarget.value)}
            onKeyDown={(e) => {
              if (e.key === 'Enter') {
                e.currentTarget.blur()
              } else if (e.key === 'Escape') {
                e.currentTarget.value = stack.title
                e.currentTarget.blur()
              }
            }}
          />
        ) : (
          <span>{title(item)}</span>
        )}
      </>
    )
  }

  const render = (item: Item) => {
    const moved = move?.keys.has(moveKey(item))
    const x = item.x + (moved ? move!.dx : 0)
    const y = item.y + (moved ? move!.dy : 0)
    const selected = selection.has(item.key)
    const image = images.get(item.card.id)
    return (
      <S.Box
        key={item.key}
        data-key={item.key}
        style={{
          width: item.width,
          height: item.height,
          transform: `translate3d(${x}px, ${y}px, 0)`,
        }}
      >
        {item.type === 'header' ? (
          <S.Header $selected={selected}>▾ {label(item)}</S.Header>
        ) : (
          <>
            {item.type === 'stack'
              && [2, 1].map((i) => (
                <S.Sheet
                  key={i}
                  style={{ transform: `translate(${i * 8}px, ${-i * 8}px)` }}
                />
              ))}
            <S.Picture
              $selected={selected}
              $active={item.type === 'tab' && item.card.active}
            >
              {image ? (
                <img
                  className='shot'
                  src={image}
                  alt=''
                  draggable={false}
                />
              ) : (
                item.card.favicon && (
                  <img
                    className='icon'
                    src={item.card.favicon}
                    alt=''
                  />
                )
              )}
              {item.type === 'tab' && (
                <S.Close
                  data-close
                  aria-label='×'
                  tabIndex={-1}
                >
                  ×
                </S.Close>
              )}
            </S.Picture>
            <S.Caption>
              {item.card.favicon && (
                <img
                  src={item.card.favicon}
                  alt=''
                />
              )}
              {label(item)}
            </S.Caption>
          </>
        )}
      </S.Box>
    )
  }

  const size = () => surface.current!.getBoundingClientRect()

  return (
    <S.Surface
      ref={surface}
      tabIndex={0}
      aria-label={getLocale('canvas')}
      $panning={panning}
      onMouseDown={onMouseDown}
    >
      <S.World
        style={{
          transform:
            `translate3d(${view.panX}px, ${view.panY}px, 0) `
            + `scale(${view.zoom})`,
        }}
      >
        {items.map(render)}
      </S.World>
      {band && (
        <S.Band
          style={{
            left: band.x,
            top: band.y,
            width: band.width,
            height: band.height,
          }}
        />
      )}
      <S.Controls onMouseDown={(e) => e.stopPropagation()}>
        <button
          onClick={() =>
            changeView(showAll(items, size().width, size().height), true)
          }
        >
          {getLocale('showAll')}
        </button>
        <button
          onClick={() =>
            changeView(
              zoomAt(
                view,
                { x: size().width / 2, y: size().height / 2 },
                1 / view.zoom,
              ),
              true,
            )
          }
        >
          {getLocale('actualSize')}
        </button>
      </S.Controls>
    </S.Surface>
  )
}

createRoot(document.getElementById('root')!).render(
  <StyledComponentsProvider>
    <Canvas />
  </StyledComponentsProvider>,
)
