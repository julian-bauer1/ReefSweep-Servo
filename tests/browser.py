"""Chromium UI integration with native controller. HTTP transport and hardware are simulated."""
import json, os, subprocess, time
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
from playwright.sync_api import sync_playwright
root=Path(__file__).resolve().parents[1]
def exercise(browser,w,h):
    proc=subprocess.Popen([root/'build/bridge'], stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
    start=time.monotonic()
    def call(command='state',value='0'):
        proc.stdin.write(f'{int((time.monotonic()-start)*1000)} 570 {command} {value}\n')
        proc.stdin.flush()
        return proc.stdout.readline().strip()
    def route(r):
        path=urlsplit(r.request.url).path[1:] or 'index.html'
        if path in ['app.js','style.css','index.html','logo.png']:
            return r.fulfill(path=root/'web'/path)
        if path=='info':return r.fulfill(body="Test · D2")
        body=parse_qs(r.request.post_data or '')
        if path=='state':data=call()
        elif path=='action':data=call(body['cmd'][0],body['value'][0])
        elif path=='config':
            assert int(body['id'][0])==json.loads(call())['id']
            data=call('config',body['v'][0])
        else: return r.abort()
        return r.fulfill(status=400 if data=='ERR' else 200,body=data,content_type='application/json')
    p=browser.new_page(viewport={'width':w,'height':h},locale="de-DE",has_touch=w<600)
    p.route('**/*',route)
    errors=[]
    p.on('pageerror',lambda err:errors.append(str(err)))
    p.set_default_timeout(10000)
    def snap(name):
        p.wait_for_timeout(100)
        assert not errors,errors
        assert p.evaluate("document.documentElement.scrollWidth<=innerWidth"),name
        p.screenshot(path=root/f'build/{name}{w}.png',full_page=w>=600)
    def wait(expr):p.wait_for_function('!busy && ('+expr+')')
    def drag(selector,dx,dy):
        p.locator(selector).scroll_into_view_if_needed()
        b=p.locator(selector).bounding_box()
        x,y=b['x']+b['width']/2,b['y']+b['height']/2
        p.mouse.move(x,y);p.mouse.down();p.mouse.move(x+dx,y+dy,steps=6);p.mouse.up()
    try:
        p.goto('http://servo.test/')
        p.wait_for_selector('#play')
        p.click('#play');wait('state.mode===1')
        snap("home")
        p.click('#feed');wait('state.mode===4')
        p.click('#play');wait('state.mode===1')
        p.click('#play');wait('state.mode===2')
        p.click('#manual');p.locator('#aim').fill('-30');p.click('#go');wait('state.target===-30 && state.mode===3')
        p.click('#off');wait('state.mode===0')
        p.click('nav [data-page=profiles]')
        p.click('#add');p.click('#add')
        assert p.locator('#add').is_disabled()
        drag('#preview [data-move="8"]',20,2)
        assert p.locator('#f18').input_value()!='0'
        for i,k in enumerate([20,20,-30]):
            p.fill('#f'+str(18+2*i),str(k));p.fill('#f'+str(19+2*i),str(3+i))
        p.click('#saveProfile');assert p.locator('#message.error').is_visible()
        p.fill('#f20','0');p.click('#saveProfile');wait('state.v[18]==20 && state.v[23]==5')
        p.locator('#message').wait_for(state='hidden')
        p.evaluate("window.scrollTo(0,0)")
        snap('profiles')
        p.click('#moon');p.check('#park');p.fill('#f31','-12');p.click('#saveProfile');wait('state.v[30]==1')
        p.click('nav [data-page=schedule]')
        p.check('#enabled')
        p.evaluate("window.originalHandle=document.querySelector('#ring [data-move]')")
        p.wait_for_timeout(900)
        assert p.evaluate("window.originalHandle.isConnected")
        drag('#ring [data-move="1"]',-12,30)
        assert p.locator('#day').input_value()!='08:00'
        p.fill('#day','08:00');p.click('#saveSchedule');wait('state.v[0]===1')
        p.locator('#message').wait_for(state='hidden')
        p.evaluate("window.scrollTo(0,0)")
        snap('schedule')
        p.click('#settingsBtn');snap('settings')
        p.click('nav [data-page=home]')
        p.click('#play');wait('state.mode===1')
        p.wait_for_timeout(2000)
        p.evaluate("window.scrollTo(0,0)")
        snap('active')
        assert json.loads(call())['v'][18:24]==[20,3,0,4,-30,5]
        print('PASS Chromium',w,h,flush=True)
    finally:
        if errors:print(errors)
        p.close();proc.terminate();proc.wait()
with sync_playwright() as pw:
    with pw.chromium.launch(executable_path=os.getenv('CHROMIUM'),args=['--no-sandbox']) as browser:
        for size in [(390,844),(1440,970),(320,660)]:exercise(browser,*size)
