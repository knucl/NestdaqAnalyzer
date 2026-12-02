# Nestdaq Analyzer

Online analysis tools for Nestdaq data acquisition system.

**現在開発段階です (Currently in development stage)**

## Project Structure

*   **NestdaqTFSlicer**: Library for unpacking TimeFrames and slicing data. Contains `TFSlicerUnpacker` and `UnpackTdc`.
*   **analyzer**: Executables for online analysis.
    *   `OnlineAnalysisSlicer`: Reads TimeFrames, slices them based on triggers, and creates histograms.
    *   `OnlineAnalysisTFBuilder`: Online Event Builder and Analysis Node.

## Build Instructions

```bash
mkdir build
cd build
cmake ..
make -j4
```

## Dependencies
*   FairMQ
*   ROOT
*   Boost
*   NestdaqUnpacker (expected at `/home/unidaq/repos/NestdaqUnpacker`)
## save-pdf: all canvases into one PDF

`save-pdf` (installed in `bin/` with `canvases2pdf.C`) writes every canvas
of a running online analyzer into one PDF, one canvas per page. It reads the
canvases from the analyzer's web server as the browser does, so the analyzer
keeps running.

```bash
save-pdf 8889                       # all canvases of http://localhost:8889
save-pdf 8888 -o run0123.pdf        # choose the file name
save-pdf 8889 --only Detector       # only the detector canvases
save-pdf http://testpc:8889         # another host
```

Without `-o` the file is `canvases_<port>_<date>_<time>.pdf` in the current
directory. Needs python3 and ROOT (`root` in PATH).
