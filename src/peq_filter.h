#ifndef PEQ_FILTER_H
#define PEQ_FILTER_H

#include <vector>     
#include <cmath>      
#include <algorithm>  
#include <complex>    

#ifndef M_PI
#define M_PI 3.14159265358979323846  // 圆周率常量定义
#endif

/**
 * 峰值滤波器类
 * 实现参数均衡器(PEQ)的峰值/陷波滤波功能
 * 可以在指定频率处进行增益或衰减调整
 */
class PeakingFilter {
private:
    double fc;          // 中心频率 (Hz)
    double q;           // 品质因数 (Q值)
    double gain;        // 增益 (dB)
    double fs;          // 采样率 (Hz)
    std::vector<double> frequencies;        // 频率点数组
    std::vector<double> frequency_response; // 频率响应数组
    
    // 参数优化边界
    double min_fc = 20.0;      // 最小中心频率 (Hz)
    double max_fc = 20000.0;   // 最大中心频率 (Hz)
    double min_q = 0.1;        // 最小Q值
    double max_q = 10.0;       // 最大Q值
    double min_gain = -10.0;   // 最小增益 (dB)
    double max_gain = 10.0;    // 最大增益 (dB)
    
public:
    /**
     * 构造函数
     * @param freqs 频率点数组
     * @param sample_rate 采样率，默认48kHz
     */
    PeakingFilter(const std::vector<double>& freqs, double sample_rate = 48000.0) 
        : frequencies(freqs), fs(sample_rate), fc(1000.0), q(1.0), gain(0.0) {
        updateFrequencyResponse();
    }
    
    // 参数获取函数
    double getFc() const { return fc; }     // 获取中心频率
    double getQ() const { return q; }       // 获取Q值
    double getGain() const { return gain; } // 获取增益
    double getFs() const { return fs; }     // 获取采样率
    
    // 参数设置函数
    /**
     * 设置中心频率
     * @param frequency 中心频率值，会被限制在有效范围内
     */
    void setFc(double frequency) {
        fc = std::max(min_fc, std::min(max_fc, frequency));
        updateFrequencyResponse();
    }
    
    /**
     * 设置品质因数
     * @param quality Q值，会被限制在有效范围内
     */
    void setQ(double quality) {
        q = std::max(min_q, std::min(max_q, quality));
        updateFrequencyResponse();
    }
    
    /**
     * 设置增益
     * @param gain_db 增益值(dB)，会被限制在有效范围内
     */
    void setGain(double gain_db) {
        gain = std::max(min_gain, std::min(max_gain, gain_db));
        updateFrequencyResponse();
    }
    
    /**
     * 同时设置所有参数
     * @param frequency 中心频率
     * @param quality Q值
     * @param gain_db 增益值(dB)
     */
    void setParameters(double frequency, double quality, double gain_db) {
        fc = std::max(min_fc, std::min(max_fc, frequency));
        q = std::max(min_q, std::min(max_q, quality));
        gain = std::max(min_gain, std::min(max_gain, gain_db));
        updateFrequencyResponse();
    }
    
    // 获取参数边界值
    double getMinFc() const { return min_fc; }     // 获取最小中心频率
    double getMaxFc() const { return max_fc; }     // 获取最大中心频率
    double getMinQ() const { return min_q; }       // 获取最小Q值
    double getMaxQ() const { return max_q; }       // 获取最大Q值
    double getMinGain() const { return min_gain; } // 获取最小增益
    double getMaxGain() const { return max_gain; } // 获取最大增益
    
    /**
     * 获取频率响应
     * @return 频率响应数组的常量引用
     */
    const std::vector<double>& getFrequencyResponse() const {
        return frequency_response;
    }
    
    /**
     * 双二阶滤波器系数结构
     * 用于实现数字滤波器的传递函数
     */
    struct BiquadCoefficients {
        double b0, b1, b2;  // 分子系数
        double a0, a1, a2;  // 分母系数
    };
    
    /**
     * 计算双二阶滤波器系数
     * 基于当前滤波器参数生成数字滤波器系数
     * @return 双二阶滤波器系数结构
     */
    BiquadCoefficients getBiquadCoefficients() const {
        BiquadCoefficients coeffs;
        
        double A = std::pow(10.0, gain / 40.0);  // 线性增益的平方根
        double omega = 2.0 * M_PI * fc / fs;     // 归一化角频率
        double sin_omega = std::sin(omega);
        double cos_omega = std::cos(omega);
        double alpha = sin_omega / (2.0 * q);    // 带宽参数
        
        // 峰值均衡器系数计算
        coeffs.b0 = 1.0 + alpha * A;
        coeffs.b1 = -2.0 * cos_omega;
        coeffs.b2 = 1.0 - alpha * A;
        coeffs.a0 = 1.0 + alpha / A;
        coeffs.a1 = -2.0 * cos_omega;
        coeffs.a2 = 1.0 - alpha / A;
        
        return coeffs;
    }
    
    /**
     * 根据目标响应初始化滤波器参数
     * 分析目标响应曲线，自动设置合适的滤波器参数
     * @param target_response 目标频率响应数组
     */
    void initializeFromTarget(const std::vector<double>& target_response) {
        if (target_response.size() != frequencies.size()) {
            return;  // 数组大小不匹配，直接返回
        }
        
        // 寻找最大绝对偏差的频率点
        double max_deviation = 0.0;
        size_t max_index = 0;
        
        for (size_t i = 0; i < target_response.size(); ++i) {
            double deviation = std::abs(target_response[i]);
            if (deviation > max_deviation) {
                max_deviation = deviation;
                max_index = i;
            }
        }
        
        if (max_deviation > 0.1) {  // 只有在存在显著偏差时才初始化
            fc = frequencies[max_index];      // 设置中心频率为最大偏差点
            gain = target_response[max_index]; // 设置增益为该点的响应值
            
            // 根据峰值/陷波的宽度估算Q值
            double half_gain = gain * 0.7071067811;  
            size_t left_index = max_index;
            size_t right_index = max_index;
            
            // 寻找-3dB点（半功率点）
            while (left_index > 0 && std::abs(target_response[left_index]) > std::abs(half_gain)) {
                left_index--;
            }
            while (right_index < target_response.size() - 1 && std::abs(target_response[right_index]) > std::abs(half_gain)) {
                right_index++;
            }
            
            // 根据带宽计算Q值
            if (right_index > left_index) {
                double bandwidth = frequencies[right_index] - frequencies[left_index];
                q = fc / bandwidth;  // Q = 中心频率 / 带宽
                q = std::max(min_q, std::min(max_q, q));  // 限制在有效范围内
            }
        }
        
        updateFrequencyResponse();
    }
    
private:
    /**
     * 更新频率响应
     * 根据当前滤波器参数计算所有频率点的响应值
     */
    void updateFrequencyResponse() {
        frequency_response.resize(frequencies.size());
        
        for (size_t i = 0; i < frequencies.size(); ++i) {
            double f = frequencies[i];
            double omega = 2.0 * M_PI * f / fs;  // 归一化角频率
            
            // 计算 z = e^(jω)
            std::complex<double> z = std::exp(std::complex<double>(0.0, omega));
            std::complex<double> z_inv = 1.0 / z;      // z^(-1)
            std::complex<double> z_inv2 = z_inv * z_inv; // z^(-2)
            
            // 获取双二阶滤波器系数
            auto coeffs = getBiquadCoefficients();
            
            // 双二阶传递函数 H(z) = (b0 + b1*z^-1 + b2*z^-2) / (a0 + a1*z^-1 + a2*z^-2)
            std::complex<double> numerator = coeffs.b0 + coeffs.b1 * z_inv + coeffs.b2 * z_inv2;
            std::complex<double> denominator = coeffs.a0 + coeffs.a1 * z_inv + coeffs.a2 * z_inv2;
            
            std::complex<double> H = numerator / denominator;
            
            // 转换为dB幅度
            double magnitude = std::abs(H);
            frequency_response[i] = 20.0 * std::log10(std::max(magnitude, 1e-10));
        }
    }
};

#endif // PEQ_FILTER_H