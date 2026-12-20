"""Offline Playwright tests for NEXUS postcards. Chrome stays muted throughout."""
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import wave
import zlib

from PIL import Image
from playwright.sync_api import sync_playwright, expect
from browser_audio import check_audio_clock, configure_audio

path=Path('build/Vitrazh.html').absolute()
gift=path.with_name('NEXUS-Home.html')
out=path.parent/'os'/'vitra-ui'
out.mkdir(parents=True,exist_ok=True)
axe=Path('build/axe.js')
sizes=[(1440,900),(1024,768),(768,1024),(375,812),(320,568)]


def pixels(source,art,frame):
    """Compare every decoded RGB byte with NXA1, including all scaled rows."""
    assert source.size==(640,480)
    colors=[art[8+i*4:11+i*4][::-1] for i in range(16)]
    start=72+768*frame
    assert source.convert('RGB').tobytes()==b''.join(
        b''.join(colors[i]*20 for i in art[a:a+32])*20 for a in range(start,start+768,32))


def check(browser,tmp):
    errors=[]
    def visit(file=path,width=1440,height=900,touch=False,fail=False):
        tab=browser.new_page(viewport=dict(width=width,height=height),has_touch=touch,
                             accept_downloads=True,reduced_motion='reduce' if touch else 'no-preference')
        tab.set_default_timeout(6000)
        tab.on('pageerror',lambda err:errors.append(str(err)))
        tab.on('console',lambda msg:errors.append(msg.text) if msg.type=='error' else None)
        tab.on('request',lambda r:errors.append(r.url) if r.url.startswith('http') else None)
        tab.add_init_script("""
        window.metrics={cls:0,lcp:0};
        new PerformanceObserver(l=>l.getEntries().forEach(e=>{if(!e.hadRecentInput)metrics.cls+=e.value})).observe({type:'layout-shift',buffered:true})
        new PerformanceObserver(l=>l.getEntries().forEach(e=>metrics.lcp=e.startTime)).observe({type:'largest-contentful-paint',buffered:true})
        """)
        configure_audio(tab, denied=fail)
        tab.goto(file.as_uri())
        if axe.exists():
            tab.add_script_tag(path=str(axe))
        assert tab.evaluate('opens')==0
        return tab

    def audit(tab):
        if axe.exists():
            issues=tab.evaluate("""async()=> (await axe.run()).violations.map(v=>[v.id,v.nodes.map(n=>n.target)])""")
            assert not issues,issues

    def capture(tab,tag):
        tab.wait_for_timeout(130)
        assert tab.evaluate('document.documentElement.scrollWidth<=innerWidth'),tag
        tab.screenshot(path=out/(tag+'.png'),full_page=True)

    def download(tab,selector):
        with tab.expect_download() as save:
            if selector.startswith('#'):
                tab.click(selector)
            else:
                tab.keyboard.press(selector)
        return save.value.suggested_filename,save.value.path().read_bytes()

    def export(tab,kind):
        tab.click('#exports')
        if kind in ('nxv','page'):
            tab.click('#letter')
        return download(tab,'#'+kind)[1]

    def put(tab,name,data):
        tab.set_input_files('#import',dict(name=name,mimeType='application/octet-stream',buffer=data))

    p=visit()
    assert p.locator('#palette button').count()==16
    assert p.locator('#frames button').count()==4
    print('axe',p.evaluate('window.axe?.version'),flush=True)
    for w,h in sizes:
        p.set_viewport_size(dict(width=w,height=h))
        capture(p,str(w))
        if w in (1440,375):
            audit(p)
        if w==1440: print('first paint',p.evaluate('metrics'),flush=True)
    p.set_viewport_size(dict(width=1440,height=900))
    p.keyboard.press('Tab')
    expect(p.locator('#help')).to_be_focused()
    p.keyboard.press('Enter')
    expect(p.locator('#close')).to_be_focused()
    p.keyboard.press('Escape')
    expect(p.locator('#help')).to_be_focused()
    name,original=download(p,'Control+s')
    assert name=='lake.nxa' and original[:4]==b'NXA1' and len(original)==3144
    assert export(p,'gif')==path.with_name('NEXUS-Lake.gif').read_bytes()
    with Image.open(BytesIO(export(p,'gif'))) as loop:
        assert loop.info['loop']==0 and loop.n_frames==4
        ms=0
        for i in range(4):
            loop.seek(i)
            pixels(loop,original,i)
            ms+=loop.info['duration']
        assert ms==2310
    p.click('#grid')
    p.click('#ghost')
    p.locator('#frames button').nth(2).click()
    with Image.open(BytesIO(export(p,'png'))) as pic:
        pixels(pic,original,2)
    assert download(p,'#save')[1]==original

    # A single long pointer gesture is interpolated by the NEX editor.
    p.keyboard.press('Control+o')
    p.click('#blank')
    capture(p,'empty')
    rect=p.locator('#canvas').bounding_box()
    def point(x,y):
        return rect['x']+(x+.5)*rect['width']/32,rect['y']+(y+.5)*rect['height']/24
    p.click('#mirror')
    p.locator('#palette button').nth(13).click()
    p.mouse.move(*point(3,0))
    p.mouse.down()
    p.mouse.move(*point(3,23))
    p.mouse.up()
    expect(p.locator('#edited')).to_be_visible()
    p.click('#open')
    p.click('#lake')
    expect(p.locator('#unsaved')).to_be_visible()
    p.click('#cancel')
    expect(p.locator('#edited')).to_be_visible()
    p.keyboard.press('Control+z')
    expect(p.locator('#edited')).to_be_hidden()
    p.keyboard.press('Control+y')
    p.keyboard.press('Control+d')
    data=download(p,'Control+s')[1]
    assert data[72:]==bytes([0,0,0,13]+24*[0]+[13,0,0,0])*48+bytes(1536)
    p.keyboard.press('i')
    p.mouse.click(*point(25,2))
    expect(p.locator('#palette button').first).to_have_attribute('aria-pressed','true')
    p.mouse.move(0,0)
    p.keyboard.press('m')
    p.keyboard.press('3')
    p.locator('#canvas').focus()
    p.keyboard.press('ArrowRight')
    p.keyboard.press('Enter')
    p.keyboard.press('Shift+ArrowUp')
    p.keyboard.press('t')
    p.click('#open')
    p.click('#lake')
    name,changed=download(p,'#keep')
    assert name=='glass.nxa' and changed[7]==1
    assert changed[72+768+11*32+16]==changed[72+768+10*32+16]==4
    assert download(p,'#save')[1]==original
    p.click('#open')
    with p.expect_file_chooser() as picker:
        p.click('#choose')
    picker.value.set_files(dict(name='long_name_in_home19.nxa',mimeType='application/octet-stream',buffer=changed))
    expect(p.locator('#filename')).to_have_text('long_name_in_home19.nxa')
    p.click('#rename')
    p.locator('#title').fill('mirror')
    p.keyboard.press('Enter')
    assert download(p,'#save')==('mirror.nxa',changed)
    p.click('#clear')
    p.click('#open')
    p.click('#lake')
    p.click('#discard')
    assert download(p,'#save')[1]==original
    for suffix,bad in [('nxv',b'NXV1'),('nxm',b'0'*42),('nxa',b'1'*3144)]:
        put(p,'bad.'+suffix,bad)
        expect(p.locator('#error')).to_be_visible()
        capture(p,'bad-'+suffix)
        assert download(p,'#save')[1]==original

    p.select_option('#tracks','polar')
    track=export(p,'nxm')
    assert track.startswith(b'NXM2\n076\n')
    put(p,'blue.nxm',track)
    expect(p.locator('#tracks')).to_have_value('custom')
    assert export(p,'nxm')==track
    with wave.open(BytesIO(export(p,'wav'))) as recording:
        assert recording.getparams()[:4]==(2,2,48000,(720000//76)*256)
        assert any(recording.readframes(960))
    p.click('#listen')
    expect(p.locator('#listen')).to_have_attribute('aria-label','Отменить подготовку')
    p.click('#listen')
    expect(p.locator('#listen')).to_have_attribute('aria-label','Включить музыку')
    p.keyboard.press('F9')
    expect(p.locator('#listen')).to_have_attribute('aria-label','Пауза в музыке',timeout=15000)
    check_audio_clock(p)
    p.click('#mute')
    expect(p.locator('#volume')).to_have_value('0')
    p.click('#mute')
    expect(p.locator('#volume')).to_have_value('40')
    p.select_option('#tracks','rain')
    expect(p.locator('#listen')).to_have_attribute('aria-label','Пауза в музыке',timeout=15000)
    check_audio_clock(p)
    p.click('#listen')
    assert p.evaluate('opens')==1
    p.select_option('#tracks','custom')

    # A signature is data, never markup, including after a second HTML transfer.
    caption='Ё · «Привет» </script><img src=x> → №42'
    p.click('#exports')
    p.click('#letter')
    p.fill('#message','☕')
    p.click('#nxv')
    expect(p.locator('#composeError')).to_be_visible()
    p.fill('#message',caption)
    raw=download(p,'#nxv')[1]
    assert raw[:4]==b'NXV1' and raw[8:3152]==original and raw[3152:3689]==track
    assert raw[3689:-4]==caption.encode() and zlib.crc32(raw[:-4])==int.from_bytes(raw[-4:],'little')
    p.evaluate("document.body.insertAdjacentHTML('beforeend','<small>never-copy-dom</small>')")
    html=export(p,'page')
    assert b'never-copy-dom' not in html and b'<img src=x>' not in html
    put(p,'music.nxv',raw)
    expect(p.locator('#caption')).to_have_text(caption)
    p.click('#silent')
    expect(p.locator('#cinemaControls')).to_be_visible()
    p.keyboard.press('Tab')
    expect(p.locator('#return')).to_be_focused()
    assert p.evaluate('opens')==1
    p.keyboard.press('Escape')
    expect(p.locator('#wide')).to_be_focused()
    assert download(p,'#save')[1]==original
    assert export(p,'nxm')==track
    p.close()

    for i in range(2):
        packet=tmp/f'letter{i}.html'
        packet.write_bytes(html)
        tab=visit(packet)
        expect(tab.locator('#caption')).to_have_text(caption)
        assert not tab.locator('img').count()
        tab.click('#edit')
        assert download(tab,'#save')[1]==original
        assert export(tab,'nxv')==raw
        html=export(tab,'page')
        assert len(html)==packet.stat().st_size
        tab.close()

    m=visit(gift,375,812,True)
    audit(m)
    capture(m,'gift375')
    expect(m.locator('#enjoy')).to_be_focused()
    m.tap('#enjoy')
    expect(m.locator('#audio')).to_have_attribute('aria-label','Пауза в музыке',timeout=15000)
    m.wait_for_timeout(2600)
    assert m.locator('#cinemaControls').evaluate('e=>getComputedStyle(e).opacity')=='1'
    m.tap('#return')
    m.tap('#listen')
    assert export(m,'nxv')==path.with_name('home.nxv').read_bytes()
    m.tap('#clear')
    m.locator('#palette button').nth(12).tap()
    m.tap('#canvas',position={'x':4,'y':4})
    assert download(m,'#save')[1][72:72+768]==bytes([12])+bytes(767)
    m.set_viewport_size(dict(width=320,height=568))
    m.click('#rename')
    m.fill('#title','long_name_in_home19')
    m.keyboard.press('Enter')
    capture(m,'long-name')
    m.click('#exports')
    m.click('#letter')
    m.fill('#message','Щ'*48)
    capture(m,'long-caption')
    m.keyboard.press('Escape')
    m.close()

    denied=visit(gift,fail=True)
    capture(denied,'gift1440')
    denied.click('#enjoy')
    expect(denied.locator('#error')).to_have_text('Звук недоступен. Разреши воспроизведение и попробуй ещё раз.')
    capture(denied,'denied')
    denied.keyboard.press('Escape')
    expect(denied.locator('#listen')).to_have_attribute('aria-label','Включить музыку')
    assert export(denied,'nxv')==path.with_name('home.nxv').read_bytes()
    denied.close()
    assert not errors,errors
    print('PASS offline Vitrazh, full RGB GIF + PNG, mouse, touch, keyboard, Web Audio, WAV, NXV and HTML × 2',
          'axe active' if axe.exists() else 'axe skipped')


with TemporaryDirectory() as work, sync_playwright() as pw:
    chrome=pw.chromium.launch(executable_path=os.environ.get('CHROME','/usr/bin/google-chrome'),args=['--mute-audio'])
    print('Chrome',chrome.version,flush=True)
    try:
        check(chrome,Path(work))
    finally:
        chrome.close()
