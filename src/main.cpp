#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include "auto_eq_processor.h"
#include "frequency_response.h"
#include "peq_filter.h"

int main() {

    std::string outdata = "outdata/";
    std::string original_file = "data/original.txt";
    std::string target_file = "data/target.txt";

    FrequencyResponse original_response;
    FrequencyResponse target_response;

    try {
        original_response.loadFromFile(original_file);
    } catch (const std::exception& e) {
        std::cerr << "Error loading original response: " << e.what() << std::endl;
        return 1;
    }

    try {
        target_response.loadFromFile(target_file);
    } catch (const std::exception& e) {
        std::cerr << "Error loading target response: " << e.what() << std::endl;
        return 1;
    }

    int num_filters = 10; // 定义要使用的PEQ滤波器数量
    FrequencyResponse eq_response;
    FrequencyResponse aligned_target_response;

    std::vector<PeakingFilter> peq_filters = AutoEqProcessor::process(
        original_response,
        target_response,
        num_filters,
        eq_response,
        aligned_target_response
    );

    // 保存EQ后的曲线
    std::string output_eq_file = outdata + "eq_response.txt";
    try {
        eq_response.saveToFile(output_eq_file);
    } catch (const std::exception& e) {
        std::cerr << "Error saving EQ'd response: " << e.what() << std::endl;
    }
    
    // 保存PEQ参数到文件
    std::string output_peq_file = outdata + "peq_parameters.txt";
    try {
        std::ofstream file(output_peq_file);
        if (file.is_open()) {
            file << "--- Optimized PEQ Filter Parameters ---" << std::endl;
            for (size_t i = 0; i < peq_filters.size(); ++i) {
                const auto& filter = peq_filters[i];
                file << "Filter " << i + 1 << ":" << std::endl;
                file << "  (Fc): " << filter.getFc() << " Hz" << std::endl;
                file << "  (Q): " << filter.getQ() << std::endl;
                file << "  Gain: " << filter.getGain() << " dB" << std::endl;
            }
            file << "------------------------------------" << std::endl;
            file.close();
        } else {
            std::cerr << "Unable to open file for writing: " << output_peq_file << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error saving PEQ parameters: " << e.what() << std::endl;
    }


    return 0;
}