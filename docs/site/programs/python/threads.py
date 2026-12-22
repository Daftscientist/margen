# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from threading import Thread
import margen

window = margen.Window(html="<html lang=en></html>")

def work():
    try:
        margen.Window()
    except margen.InvalidStateError as error:
        print(error.name)

thread = Thread(target=work)
thread.start()
thread.join()
