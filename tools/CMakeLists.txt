# save-pdf: writes the canvases of an online analyzer into one PDF.
# Installed as bin/save-pdf, with the ROOT macro it calls next to it.
install(PROGRAMS save-pdf.py DESTINATION bin RENAME save-pdf)
install(FILES canvases2pdf.C DESTINATION bin)
