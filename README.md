# USB printer to CUPS helper

This Linux command-line tool discovers a local USB printer through `libusb`,
reads its VID, PID, serial number, printer interface, and Bulk OUT endpoint,
then matches the serial number to a configured CUPS USB queue. It submits a
file to that queue with `lp`. You do not need to enter USB IDs or a queue name.

This is a **print submission helper, not a universal printer driver**. CUPS
still needs a working driver or Printer Application for the printer model.
The USB endpoint is used for discovery and diagnostics; CUPS and its backend
perform the actual USB transfer. The tool does not install printers or run
automatically when a website's Print button is clicked. For normal application
printing, use the configured CUPS printer in the system print dialog.

## Supported input

- PDF and plain-text `.txt` files are submitted to CUPS directly. Their
  successful printing depends on the queue's installed filters and driver.
- `.doc` and `.docx` files are converted to a temporary PDF with LibreOffice,
  submitted to CUPS, and then the temporary PDF is removed. The original file
  is left untouched.

The tool checks extensions, not document contents. A successful `lp` exit
means CUPS accepted the job; it does not prove that a page was printed.

## Dependencies and build

You need Linux, a C++17 compiler, Make, `pkg-config`, libusb development
headers, a running CUPS scheduler with the `lp`, `lpstat`, and `lpoptions`
commands, and an already configured USB printer queue. LibreOffice is also
required for DOC/DOCX input. On Fedora, for example:

```sh
sudo dnf install gcc-c++ make pkgconf-pkg-config libusb1-devel cups cups-client cups-filters libreoffice
sudo systemctl enable --now cups.service
make
```

Install the driver or Printer Application appropriate for your model as well.
For HP printers supported by HPLIP, `sudo dnf install hplip` may be needed.
The HP LaserJet Professional M1132 MFP additionally requires HP's proprietary
HPLIP plug-in; run `hp-plugin -i` and follow its license prompt. The plug-in
is **not** included in this repository. Other printers may require different
vendor software, or may work with driverless printing.

## Configure a CUPS queue

If the printer already appears in `lpstat -v` and prints from your desktop,
no additional setup is needed. Otherwise, inspect available devices and
drivers:

```sh
lpinfo -v
lpinfo -m
```

Select the device URI and a driver/model entry appropriate for your printer.
For a traditional CUPS driver, the general command is:

```sh
sudo lpadmin -p MY_PRINTER -E -v 'DEVICE_URI_FROM_LPINFO' -m 'MODEL_FROM_LPINFO'
lpstat -v
lpoptions -p MY_PRINTER -l
```

Replace the placeholders with actual values; a wrong model can make CUPS
accept jobs without producing a page. For an IPP Everywhere printer, CUPS
may use `-m everywhere` instead of a model-specific entry.

## Use

```sh
./a.out --show-printer       # Discover and match, without printing
./a.out --list-options       # Show options of the default CUPS queue
./a.out document.pdf
./a.out notes.txt
./a.out document.docx
```

The program matches a USB printer to a CUPS queue by serial number in its
device URI. If serial numbers are unavailable, it accepts only the unambiguous
case of one detected USB printer and one USB queue. It stops rather than
submitting a job when several matches are possible. Only USB devices with a
Printer-class interface and Bulk OUT endpoint are currently detected; some
printers supported by CUPS may not meet that condition.

## License and credits

The code in this repository is licensed under the [MIT License](LICENSE).
Third-party components are installed separately and retain their own licenses:
[libusb](https://github.com/libusb/libusb) is LGPL-2.1-or-later,
[CUPS](https://openprinting.org/cups/) is Apache-2.0 with exceptions, and
[LibreOffice](https://www.libreoffice.org/licenses/) uses its own open-source
licenses. HP's optional proprietary plug-in is subject to HP's separate terms.

Development assistance: OpenAI Codex and ChatGPT. Project authorship and
license remain with the repository owner.
