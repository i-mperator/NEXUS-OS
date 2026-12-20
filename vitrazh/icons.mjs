const shapes={
  letter:'M3 5h18v14H3z M3 6l9 7 9-7',
  keys:'M2 5h20v14H2z M5 9h.4 M9.5 9h.4 M14 9h.4 M18.5 9h.4 M5 12h.4 M9.5 12h.4 M14 12h.4 M18.5 12h.4 M8 15h8',
  open:'M3 19V5a1 1 0 0 1 1-1h5l2 3h8v3 M3 19l3-9h16l-3 9z',
  save:'M5 3h11l5 5v11l-2 2H5l-2-2V5z M7 3v6h9V3 M7 21v-8h10v8',
  export:'M12 3v12 M7 10l5 5 5-5 M4 15v5h16v-5',
  pen:'M4 16 17 3l4 4L8 20l-5 1z M14 6l4 4',
  undo:'M9 5 3 11l6 6 M3 11h11c5 0 7 3 7 8',
  redo:'M15 5l6 6-6 6 M21 11H10c-5 0-7 3-7 8',
  grid:'M3 3h18v18H3z M9 3v18 M15 3v18 M3 9h18 M3 15h18',
  layers:'M2 8l10-5 10 5-10 5z M2 12l10 5 10-5 M2 16l10 5 10-5',
  wide:'M3 9V3h6 M15 3h6v6 M21 15v6h-6 M9 21H3v-6',
  copy:'M9 9h12v12H9z M5 15H3V3h12v2',
  music:'M9 17V6l12-3v11 M9 9l12-3 M9 17a3.5 2.5 0 1 1-7 1 3.5 2.5 0 0 1 7-1 M21 14a3.5 2.5 0 1 1-7 1 3.5 2.5 0 0 1 7-1',
  clock:'M12 3a9 9 0 1 1 0 18 9 9 0 1 1 0-18 M12 7v5l3 2',
  brush:'M8 14 18 3a2 2 0 0 1 3 3L11 17 M11 17c0 3-3 4-9 4 3-2 1-7 6-7l3 3z',
  pick:'M14 5l2 2 3-4a2 2 0 0 1 3 3l-5 3 2 2 M12 5l7 7 M13 7 4 16l-1 5 5-1 9-9',
  mirror:'M12 2v3 M12 9v6 M12 19v3 M8 5 2 18h6z M16 5l6 13h-6z',
  clear:'M3 6h18 M9 6V3h6v3 M6 6l1 15h10l1-15 M10 10v7 M14 10v7',
  sound:'M3 9h4l5-4v14l-5-4H3z M16 9a5 5 0 0 1 0 6 M19 6a9 9 0 0 1 0 12',
  mute:'M3 9h4l5-4v14l-5-4H3z M16 10l5 5 M16 15l5-5',
  down:'M6 9l6 6 6-6',
  back:'M21 12H3 M10 5l-7 7 7 7',
  close:'M5 5l14 14 M19 5 5 19',
  new:'M4 4h16v16H4z M12 8v8 M8 12h8',
  mountain:'M3 4h18v16H3z M3 17l6-6 5 5 3-3 4 4 M16 8h.1',
  film:'M3 3h18v18H3z M7 3v18 M17 3v18 M3 9h4 M3 15h4 M17 9h4 M17 15h4',
  play:'M7 4 20 12 7 20z',pause:'M6 5h4v14H6z M14 5h4v14h-4z',
  stop:'M6 6h12v12H6z'
}
function icon(element,name) {
  if (element.firstElementChild?.getAttribute('data-shape')===name) return
  const svg=document.createElementNS('http://www.w3.org/2000/svg','svg')
  svg.setAttribute('viewBox','0 0 24 24')
  svg.setAttribute('aria-hidden','true')
  svg.setAttribute('data-shape',name)
  const path=document.createElementNS(svg.namespaceURI,'path')
  path.setAttribute('d',shapes[name])
  path.setAttribute('fill',['play','pause','stop'].includes(name)?'currentColor':'none')
  path.setAttribute('stroke','currentColor')
  path.setAttribute('stroke-width','1.75')
  path.setAttribute('stroke-linecap','round')
  path.setAttribute('stroke-linejoin','round')
  svg.append(path)
  if (element.firstElementChild?.tagName==='svg') element.firstElementChild.remove()
  element.prepend(svg)
}
for (const el of document.querySelectorAll('[data-icon]')) icon(el,el.dataset.icon)
