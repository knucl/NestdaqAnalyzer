// MetaMonitor: shows which FEs send META frames, for the online analyzers.
//
// When an FE throttles (too many hits), the STFBuilder marks its SubTimeFrame
// as META (SubTimeFrame::Header::type, see STFBuilder.cxx FinalizeSTF), and the
// TimeFrameSlicer leaves that FE out of every slice of the frame and copies its
// data only into the meta block. The hits of a META frame are therefore
// missing from the slices: this view makes that visible.
//
//   /Status/c_meta_status         text: FEs with META frames in the last window (red),
//                                 or "no META frames" (green)
//   /Status/h_meta_fraction       META frames / frames per FE in the last window
//   /Status/h_meta_frames         META frames per FE since the run start
//
// Usage:
//   InitTask: monitor.Configure(server, "STF");   (name of the frame unit, for the labels)
//   PreRun:   monitor.Reset();
//   per FE and frame: monitor.Count(fem_id, is_meta);
//   display:  monitor.Update();   (closes the window every window_sec seconds)

#ifndef NESTDAQ_ANALYZER_META_MONITOR_H_
#define NESTDAQ_ANALYZER_META_MONITOR_H_

// Default struct packing for everything below (see DetectorView.h).
#pragma pack(push)
#pragma pack()

#include <chrono>
#include <cstdint>
#include <ctime>
#include <map>
#include <sstream>
#include <string>

#include <fairlogger/Logger.h>

#include "TCanvas.h"
#include "TH1.h"
#include "THttpServer.h"
#include "TPaveText.h"

class MetaMonitor {
public:
    void Configure(THttpServer* server, const std::string& unit, double window_sec = 10.0)
    {
        fServer    = server;
        fUnit      = unit;
        fWindowSec = window_sec;
        if (fCanvas) return;  // InitTask can run again after a reset

        fFrames = new TH1D("h_meta_frames", ("META " + fUnit + "s per FE since the run start;FE;META " + fUnit + "s").c_str(), 1, 0, 1);
        fFrames->SetCanExtend(TH1::kAllAxes);
        fFrames->SetFillColor(kRed - 9);
        fFrames->SetStats(false);

        fFraction = new TH1D("h_meta_fraction", "", 1, 0, 1);
        fFraction->SetCanExtend(TH1::kAllAxes);
        fFraction->SetFillColor(kRed - 9);
        fFraction->SetStats(false);
        fFraction->SetMinimum(0);
        fFraction->SetMaximum(1.05);

        fCanvas = new TCanvas("c_meta_status", "META frames (FE throttling)", 900, 500);
        fText   = new TPaveText(0.02, 0.02, 0.98, 0.98, "NDC");
        fText->SetTextAlign(12);
        fText->SetTextFont(42);
        fText->SetBorderSize(1);
        fCanvas->cd();
        fText->Draw();

        if (fServer) {
            fServer->Register("/Status", fCanvas);
            fServer->Register("/Status", fFraction);
            fServer->Register("/Status", fFrames);
            fServer->SetItemField("/Status", "_monitoring", "1000");
        }
        Reset();
    }

    void Reset()
    {
        fCounters.clear();
        if (fFrames)   fFrames->Reset();
        if (fFraction) fFraction->Reset();
        fWindowStart = Clock::now();
        if (fText) ShowText({}, false, 0);
    }

    // One frame (STF or HBF) of one FE.
    void Count(uint32_t fem_id, bool is_meta)
    {
        auto& c = fCounters[fem_id];
        ++c.window_frames;
        if (is_meta) {
            ++c.window_meta;
            if (fFrames) fFrames->Fill(IpString(fem_id).c_str(), 1.0);
        }
    }

    // Call from the display update: closes the window when it is over.
    void Update()
    {
        if (!fCanvas) return;
        const double elapsed = std::chrono::duration<double>(Clock::now() - fWindowStart).count();
        if (elapsed < fWindowSec) return;

        std::map<uint32_t, Counter> window;
        uint64_t total_frames = 0;
        bool any_meta = false;
        for (auto& [fem_id, c] : fCounters) {
            total_frames += c.window_frames;
            if (c.window_frames == 0) continue;
            window[fem_id] = c;
            if (c.window_meta > 0) any_meta = true;
        }

        fFraction->Reset();
        fFraction->SetTitle(("META " + fUnit + "s / " + fUnit + "s per FE, last " + Seconds() + " s;FE;fraction").c_str());
        for (auto& [fem_id, c] : window) {
            const int bin = fFraction->GetXaxis()->FindBin(IpString(fem_id).c_str());
            fFraction->SetBinContent(bin, static_cast<double>(c.window_meta) / c.window_frames);
        }

        ShowText(window, any_meta, total_frames);
        if (any_meta) {
            std::ostringstream os;
            os << "META " << fUnit << "s (FE throttling) in the last " << Seconds() << " s:";
            for (auto& [fem_id, c] : window) {
                if (c.window_meta > 0) os << " " << IpString(fem_id) << " " << c.window_meta << "/" << c.window_frames;
            }
            LOG(warn) << os.str();
        }

        for (auto& [fem_id, c] : fCounters) c.window_frames = c.window_meta = 0;
        fWindowStart = Clock::now();
    }

private:
    using Clock = std::chrono::steady_clock;
    struct Counter {
        uint64_t window_frames = 0;
        uint64_t window_meta   = 0;
    };

    static std::string IpString(uint32_t fem_id)
    {
        return std::to_string((fem_id >> 24) & 0xff) + "." + std::to_string((fem_id >> 16) & 0xff) + "."
             + std::to_string((fem_id >> 8) & 0xff) + "." + std::to_string(fem_id & 0xff);
    }

    std::string Seconds() const
    {
        std::ostringstream os;
        os << fWindowSec;
        return os.str();
    }

    static std::string Now()
    {
        char buf[16];
        const std::time_t t = std::time(nullptr);
        std::strftime(buf, sizeof(buf), "%H:%M:%S", std::localtime(&t));
        return buf;
    }

    void ShowText(const std::map<uint32_t, Counter>& window, bool any_meta, uint64_t total_frames)
    {
        fText->Clear();
        fText->AddText(("META " + fUnit + "s (FE throttling), last " + Seconds() + " s, updated " + Now()).c_str());
        if (total_frames == 0) {
            fText->SetFillColor(kGray);
            fText->AddText("no data");
        } else if (!any_meta) {
            fText->SetFillColor(kGreen - 9);
            fText->AddText(("OK: no META " + fUnit + "s").c_str());
        } else {
            fText->SetFillColor(kRed - 9);
            for (auto& [fem_id, c] : window) {
                if (c.window_meta == 0) continue;
                std::ostringstream os;
                os << "FE " << IpString(fem_id) << ": " << c.window_meta << " / " << c.window_frames << " " << fUnit
                   << "s are META (" << static_cast<int>(100.0 * c.window_meta / c.window_frames + 0.5)
                   << "%), its hits are not in the slices";
                fText->AddText(os.str().c_str());
            }
        }
        fCanvas->Modified();
        fCanvas->Update();
    }

    THttpServer* fServer   = nullptr;
    std::string  fUnit     = "frame";
    double       fWindowSec = 10.0;
    TH1D*        fFrames   = nullptr;
    TH1D*        fFraction = nullptr;
    TCanvas*     fCanvas   = nullptr;
    TPaveText*   fText     = nullptr;
    std::map<uint32_t, Counter> fCounters;
    Clock::time_point fWindowStart = Clock::now();
};

#pragma pack(pop)

#endif
