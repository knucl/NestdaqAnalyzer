// canvases2pdf.C: write canvases saved as JSON (THttpServer root.json) into one PDF.
//   root -l -b -q 'canvases2pdf.C("list.txt", "out.pdf")'
// list.txt: one line per canvas, "<json file>\t<page title>".
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "TBufferJSON.h"
#include "TCanvas.h"
#include "TROOT.h"
#include "TStyle.h"

void canvases2pdf(const char* list_file, const char* pdf)
{
    gROOT->SetBatch(kTRUE);
    gStyle->SetPaperSize(26, 20);   // landscape page filled by a 1300x1000 canvas
    std::ifstream list(list_file);
    std::vector<std::pair<std::string, std::string>> pages;
    for (std::string line; std::getline(list, line);) {
        if (line.empty()) continue;
        const auto tab = line.find('\t');
        pages.emplace_back(line.substr(0, tab), tab == std::string::npos ? "" : line.substr(tab + 1));
    }
    const std::string name = pdf;
    int n_ok = 0;
    TCanvas* out = nullptr;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        std::ifstream in(pages[i].first);
        std::stringstream ss;
        ss << in.rdbuf();
        auto* c = dynamic_cast<TCanvas*>(TBufferJSON::ConvertFromJSON(ss.str().c_str()));
        if (!c) {
            printf("skipped (not a canvas): %s\n", pages[i].second.c_str());
            continue;
        }
        // A canvas read from JSON has no window: draw a copy of it into a canvas of fixed size.
        if (!out) out = new TCanvas("canvases2pdf", "", 1300, 1000);
        out->Clear();
        out->cd();
        c->DrawClonePad();
        out->Modified();
        out->Update();
        if (n_ok == 0) out->Print((name + "[").c_str());
        out->Print(name.c_str(), ("Title:" + pages[i].second).c_str());
        delete c;
        ++n_ok;
    }
    if (out && n_ok > 0) out->Print((name + "]").c_str());
    printf("%d canvases written to %s\n", n_ok, pdf);
}
