#!/usr/bin/env python3
"""Render the test-plan cover HTML to PDF (A4) with headless Chromium."""
import asyncio
from playwright.async_api import async_playwright

HTML = "/home/z/my-project/scripts/testplan_cover_t6.html"
OUT = "/home/z/my-project/scripts/testplan_cover.pdf"


async def main():
    async with async_playwright() as p:
        browser = await p.chromium.launch(args=["--no-sandbox"])
        page = await browser.new_page()
        await page.goto(f"file://{HTML}", wait_until="networkidle")
        await page.pdf(path=OUT, width="210mm", height="297mm",
                       print_background=True, margin={"top": "0", "bottom": "0",
                                                      "left": "0", "right": "0"})
        await browser.close()
        print("cover pdf:", OUT)


asyncio.run(main())
