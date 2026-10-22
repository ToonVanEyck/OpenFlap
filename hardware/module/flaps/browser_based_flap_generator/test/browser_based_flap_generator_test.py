import argparse
import json
from pathlib import Path
from selenium.webdriver import Chrome, ChromeOptions
from selenium.webdriver.support.ui import WebDriverWait
import os
import socketserver
import threading
import http.server
import socket
from zipfile import ZipFile

# This script hosts the browser based flap generator on a local server,
# opens the index.html file in a headless Chrome browser,
# and downloads the generated flap zip file.

class TestHTTPServer(socketserver.TCPServer):
    allow_reuse_address = True

    def server_bind(self):
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        super().server_bind()

def test(index_file_path, download_dir):
    index_file = Path(index_file_path).resolve()
    archive = Path(download_dir).resolve() / "flaps.zip"
    archive.parent.mkdir(parents=True, exist_ok=True)
    archive.unlink(missing_ok=True)
    project = json.loads((index_file.parent / "defaultFlapSet.json").read_text())

    # Serve the directory containing index.html
    os.chdir(index_file.parent)
    Handler = http.server.SimpleHTTPRequestHandler
    httpd = TestHTTPServer(("", 8000), Handler)

    def start_server():
        with httpd:
            httpd.serve_forever()

    server_thread = threading.Thread(target=start_server)
    server_thread.daemon = True
    server_thread.start()

    # Set up the ChromeOptions
    options = ChromeOptions()
    options.add_argument('--headless')
    options.add_argument('--disable-gpu')
    options.add_argument('--no-sandbox')
    options.add_argument('--disable-dev-shm-usage')
    prefs = {
    "download.default_directory": str(archive.parent),
    "download.prompt_for_download": False,
    "download.directory_upgrade": True,
    "safebrowsing.enabled": True
    }
    options.add_experimental_option("prefs", prefs)

    try:
        with Chrome(options=options) as driver:
            driver.get("http://localhost:8000/index.html")
            WebDriverWait(driver, 60).until(
                lambda browser: browser.execute_script(
                    "return typeof flapGenerator !== 'undefined' && "
                    "flapGenerator.flaps.length === arguments[0] && "
                    "flapGenerator.fontSize === arguments[1];",
                    len(project["flaps"]),
                    project["font"]["size"],
                ),
                "The default flap project did not finish loading.",
            )
            driver.execute_script("exportSvgForGerbolyzation();")
            WebDriverWait(driver, 60).until(
                lambda _: archive.is_file(),
                "The flap archive was not downloaded.",
            )
        with ZipFile(archive) as exported:
            if exported.testzip() is not None:
                raise ValueError("The downloaded flap archive is corrupt.")
            svg_files = [name for name in exported.namelist() if name.endswith(".svg")]
            if len(svg_files) != len(project["flaps"]):
                raise ValueError("The flap archive does not contain the expected SVGs.")
    finally:
        httpd.shutdown()
        httpd.server_close()
        server_thread.join()

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Run the browser-based flap generator and download the generated flap zip file.')
    parser.add_argument('index_file_path', type=str, help='Path to the index.html file')
    parser.add_argument('download_dir', type=str, help='Directory to save the downloaded file')

    args = parser.parse_args()

    test(args.index_file_path, args.download_dir)