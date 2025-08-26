#ifndef FREQUENCY_RESPONSE_H
#define FREQUENCY_RESPONSE_H

#include <vector>     
#include <fstream>    
#include <sstream>    
#include <string>     
#include <iostream>   
#include <iomanip>    
#include <stdexcept>  
#include <algorithm>  
#include <cmath>      

/**
 * 频率响应数据结构
 * 用于存储和处理音频设备的频率响应曲线数据
 * 包含频率点和对应的幅度值，以及相关的处理方法
 */
struct FrequencyResponse {
    std::vector<double> frequencies;  // 频率点数组（Hz）
    std::vector<double> magnitudes;   // 对应的幅度值数组（dB）

    /**
     * 默认构造函数
     */
    FrequencyResponse() {}
    
    /**
     * 从文件加载频率响应数据
     * @param filename 数据文件路径，格式为：频率;幅度（每行一个数据点）
     * 例如：20.0;-5.2
     *      25.0;-4.8
     */
    void loadFromFile(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + filename);
        }
        
        std::string line;
        frequencies.clear();  // 清空现有数据
        magnitudes.clear();
        
        // 逐行读取文件内容
        while (std::getline(file, line)) {
            std::stringstream ss(line);
            std::string freq_str, mag_str;
            
            // 以空格、制表符或分号为分隔符解析每行数据
            ss >> freq_str >> mag_str;
            if (!freq_str.empty() && !mag_str.empty()) {
                try {
                    double freq = std::stod(freq_str);  // 转换频率字符串为数值
                    double mag = std::stod(mag_str);    // 转换幅度字符串为数值
                    frequencies.push_back(freq);
                    magnitudes.push_back(mag);
                } catch (const std::exception&) {
                    // 跳过无效行（格式错误或无法转换的数据）
                    continue;
                }
            }
        }
        file.close();
    }
    
    /**
     * 将频率响应数据保存到文件
     * @param filename 输出文件路径
     * 输出格式：频率; 幅度（保留6位小数精度）
     */
    void saveToFile(const std::string& filename) const {
        std::ofstream file(filename);
        file << std::fixed << std::setprecision(6);  // 设置浮点数输出精度
        
        // 逐行写入频率和幅度数据
        for (size_t i = 0; i < frequencies.size(); ++i) {
            file << frequencies[i] << "; " << magnitudes[i] << std::endl;
        }
        file.close();
    }
    
    /**
     * 线性插值函数
     * 根据给定的目标频率，通过线性插值计算对应的幅度值
     * @param target_freq 目标频率点（Hz）
     * @return 插值得到的幅度值（dB）
     */
    double interpolate(double target_freq) const {
        if (frequencies.empty()) {
            return 0.0;  // 空数据返回0
        }
        
        // 如果目标频率超出数据范围，返回边界值
        if (target_freq <= frequencies.front()) {
            return magnitudes.front();  // 返回最低频率的幅度
        }
        if (target_freq >= frequencies.back()) {
            return magnitudes.back();   // 返回最高频率的幅度
        }
        
        // 在数据范围内查找插值区间
        for (size_t i = 0; i < frequencies.size() - 1; ++i) {
            if (target_freq >= frequencies[i] && target_freq <= frequencies[i + 1]) {
                // 执行线性插值计算
                // 公式：y = y1 + (x - x1) * (y2 - y1) / (x2 - x1)
                double ratio = (target_freq - frequencies[i]) / (frequencies[i + 1] - frequencies[i]);
                return magnitudes[i] + ratio * (magnitudes[i + 1] - magnitudes[i]);
            }
        }
        
        return 0.0; // 理论上不应该到达这里
    }
    
    /**
     * 重新采样到指定的频率点
     * 将当前频率响应数据重新采样到新的频率网格上
     * @param target_frequencies 目标频率点数组
     */
    void resampleTo(const std::vector<double>& target_frequencies) {
        std::vector<double> new_magnitudes;
        new_magnitudes.reserve(target_frequencies.size());  // 预分配内存提高性能
        
        // 对每个目标频率点进行插值计算
        for (double freq : target_frequencies) {
            new_magnitudes.push_back(interpolate(freq));
        }
        
        // 更新当前对象的数据
        frequencies = target_frequencies;
        magnitudes = new_magnitudes;
    }

    /**
     * 在指定频率点对齐两个频率响应的幅度基准
     * 通过调整其中一个频率响应的整体偏移量，使两者在指定频率点的幅度相等
     * 这样可以消除整体响度差异的影响，专注于频率响应曲线形状的差异
     * @param fr1 第一个频率响应对象（会被修改）
     * @param fr2 第二个频率响应对象（会被修改）
     * @param reference_freq 参考频率点（Hz），默认为100Hz
     */
    static void alignFrequencyResponsesAtFreq(FrequencyResponse& fr1, FrequencyResponse& fr2, double reference_freq = 100.0) {
        // 首先确保两个频率响应具有相同的频率网格
        alignFrequencyResponses(fr1, fr2);
        
        // 获取两个频率响应在参考频率点的幅度值
        double mag1_at_ref = fr1.interpolate(reference_freq);
        double mag2_at_ref = fr2.interpolate(reference_freq);
        
        // 计算需要调整的偏移量（以fr1为基准，调整fr2）
        double offset = mag1_at_ref - mag2_at_ref;
        
        // 将偏移量应用到fr2的所有幅度值上
        for (size_t i = 0; i < fr2.magnitudes.size(); ++i) {
            fr2.magnitudes[i] += offset;
        }
        
        std::cout << "Alignment completed at " << reference_freq << "Hz, offset: " << offset << "dB" << std::endl;
    }
    
    /**
     * 对齐两个频率响应到相同的频率网格
     * 这是一个静态方法，用于处理两个不同采样率的频率响应数据
     * 使其具有相同的频率点，便于后续的比较和计算
     * @param fr1 第一个频率响应对象（会被修改）
     * @param fr2 第二个频率响应对象（会被修改）
     */
    static void alignFrequencyResponses(FrequencyResponse& fr1, FrequencyResponse& fr2) {
        // 第一步：合并所有频率点
        std::vector<double> all_frequencies;
        all_frequencies.reserve(fr1.frequencies.size() + fr2.frequencies.size());
        
        // 将两个频率响应的所有频率点合并到一个数组中
        all_frequencies.insert(all_frequencies.end(), fr1.frequencies.begin(), fr1.frequencies.end());
        all_frequencies.insert(all_frequencies.end(), fr2.frequencies.begin(), fr2.frequencies.end());
        
        // 第二步：排序并去除重复的频率点
        std::sort(all_frequencies.begin(), all_frequencies.end());
        all_frequencies.erase(std::unique(all_frequencies.begin(), all_frequencies.end(), 
            [](double a, double b) { return std::abs(a - b) < 1e-6; }), all_frequencies.end());
        
        // 第三步：将两个频率响应都重新采样到统一的频率网格
        fr1.resampleTo(all_frequencies);
        fr2.resampleTo(all_frequencies);
    }
};

#endif // FREQUENCY_RESPONSE_H