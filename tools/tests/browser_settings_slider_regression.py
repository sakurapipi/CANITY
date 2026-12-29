"""Ordinary Web SFX settings pointer regression at 1280x720."""
import argparse
from io import BytesIO
from pathlib import Path
from statistics import median

from PIL import Image
from playwright.sync_api import sync_playwright

from browser_hybrid_input_regression import ROOT, server, wait
from browser_menu_chrome_regression import press

W,H=1280,720

def knob(page):
    image=Image.open(BytesIO(page.locator("#canvas").screenshot())).convert("RGB")
    xys=[]
    for y in range(round(H*.45),round(H*.60)):
        for x in range(round(W*.28),round(W*.72)):
            r,g,b=image.getpixel((x,y))
            if r>=210 and g>=210 and b>=235 and 0<r-g<=12 and 10<=b-r<=24:
                xys.append((x,y))
    assert len(xys)>60, f"No rendered slider knob: {len(xys)} candidate pixels."
    return round(median(x for x,_ in xys)),round(page.locator("#canvas").bounding_box()["y"]+median(y for _,y in xys))

def settings(page):
    for k in ('7','ArrowUp','ArrowUp','Enter','ArrowDown','ArrowDown','Enter'):
        press(page,k)
    wait(page,"Module._CanityProbeState()===3")

def open_slider(page):
    box=page.locator("#canvas").bounding_box()
    page.mouse.click(box["x"]+box["width"]/2,box["y"]+box["height"]*.5)
    page.wait_for_timeout(210)
    return knob(page)

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    cli.add_argument("--entry",default="index.html")
    cli.add_argument("--baseline",action="store_true")
    args=cli.parse_args()
    with server(args.dist) as origin,sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        ctx=browser.new_context(viewport={"width":W,"height":H},service_workers="block")
        ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"blob:","data:")) else r.abort())
        page=ctx.new_page()
        page.goto(origin+args.entry,wait_until="domcontentloaded")
        wait(page,"window.__canityReady && Module._CanityProbeState()===0")
        page.locator("#boot").wait_for(state="hidden")
        settings(page)
        x_left=round(W*.40)
        if args.baseline:
            try:
                open_slider(page)
            except AssertionError:
                print("W288 baseline: row click only highlights; keyboard Enter opens it")
            else:
                raise AssertionError("Baseline unexpectedly opened the SFX slider with a click.")
            press(page,"Enter")
            original,y=knob(page)
            tapped=None
            restored=original
        else:
            original,y=open_slider(page)
            page.mouse.click(x_left,y)
            page.wait_for_timeout(210)
            tapped=knob(page)[0]
            assert tapped<original-30,(original,tapped)
            press(page,"Escape")
            restored,y=open_slider(page)
            assert abs(restored-original)<=3,(original,restored)
        x_right=round(W*.59)
        page.mouse.move(x_left,y)
        page.mouse.down()
        page.wait_for_timeout(170)
        held_left=knob(page)[0]
        page.mouse.move(x_right,y,steps=9)
        page.wait_for_timeout(190)
        held_right=knob(page)[0]
        page.mouse.up()
        observed=(original,tapped,restored,held_left,held_right)
        if args.baseline:
            assert abs(held_right-held_left)<=3 and abs(held_right-restored)<=3,observed
        else:
            assert held_left<restored-40 and held_right>held_left+60,observed
            assert abs(knob(page)[0]-held_right)<=3,observed
        print("W288 plot x [before tap, tapped, after cancel, held left, held right]",observed)
        ctx.close()
        browser.close()

if __name__=="__main__":
    main()
