#ifndef TF_SLICER_UNPACKER_H
#define TF_SLICER_UNPACKER_H

#include <cstdint>
#include <vector>
#include <map>
#include <iostream>
#include <iomanip>
#include <memory>

// Include necessary headers from Nestdaq
// Paths will be handled by CMake include_directories
#include "FilterHeader.h"
#include "TimeFrameHeader.h"
#include "SubTimeFrameHeader.h"
#include "UnpackTdc.h"

class TFSlicerUnpacker {
public:
    struct SliceData {
        int slice_index;
        Filter::TrgTime trigger_info;
        // Map: FEM ID -> Vector of Raw Data
        std::map<uint32_t, std::vector<uint64_t>> data_by_fem; 
        // Map: FEM ID -> FEM Type
        std::map<uint32_t, int> fem_types;
    };

    // One FE in the meta block of the TimeFrame.
    // The TimeFrameSlicer copies the whole heartbeat frame of an FE whose
    // SubTimeFrame was META (throttling) and only the two heartbeat
    // delimiters of the others; a META FE is left out of every slice.
    struct FemStatus {
        uint32_t fem_id;
        uint32_t fem_type;
        uint32_t n_words;   // words in the heartbeat frame of the meta block
        bool     is_meta;   // n_words != 2
    };

    TFSlicerUnpacker();
    ~TFSlicerUnpacker();

    void set_data(uint64_t* data, size_t size_in_bytes);
    void unpack();

    // Accessors
    const Filter::Header* get_filter_header() const { return m_filter_header; }
    size_t get_num_slices() const;
    const std::vector<FemStatus>& get_fem_status() const { return m_fem_status; }
    const SliceData& get_slice(size_t index) const;

private:
    uint64_t* m_data = nullptr;
    size_t m_size = 0; // Size in bytes
    
    Filter::Header* m_filter_header = nullptr;
    size_t m_num_slices;
    std::vector<SliceData> m_slices;
    std::vector<FemStatus> m_fem_status;

    void parse_slices();
    void parse_meta_block(const uint8_t* byte_ptr, size_t begin, size_t end);
};

#endif // TF_SLICER_UNPACKER_H
