#ifndef OPTIMIZER_H
#define OPTIMIZER_H

#include <vector>                
#include <cmath>                 
#include <random>                
#include <algorithm>             
#include <numeric>               
#include <iostream>              
#include "frequency_response.h"  
#include "peq_filter.h"          

/**
 * PEQ优化器类
 * 使用梯度下降算法优化PEQ滤波器参数，使频率响应尽可能接近目标曲线
 * 支持多个滤波器的联合优化和参数约束
 */
class PEQOptimizer {
private:
    FrequencyResponse original;      // 原始频率响应
    FrequencyResponse target;        // 目标频率响应
    std::vector<PeakingFilter> filters;  // PEQ滤波器数组
    std::vector<double> target_diff;     // 目标与原始的差值 (Target - Original)
    double final_loss;               // 最终损失值
    
    // 优化参数
    double learning_rate = 2.33;         // 学习率，控制参数更新步长
    int max_iterations = 300;           // 最大迭代次数
    double convergence_threshold = 1e-4; // 收敛阈值
    
public:
    /**
     * 构造函数
     * @param orig 原始频率响应
     * @param targ 目标频率响应
     * @param filts PEQ滤波器数组（引用传递，会被优化修改）
     */
    PEQOptimizer(const FrequencyResponse& orig, const FrequencyResponse& targ, 
                 std::vector<PeakingFilter>& filts) 
        : original(orig), target(targ), filters(filts), final_loss(0.0) {
        
        // 计算目标差值，用于初始化滤波器
        target_diff.resize(original.magnitudes.size());
        for (size_t i = 0; i < original.magnitudes.size(); ++i) {
            target_diff[i] = target.magnitudes[i] - original.magnitudes[i];
        }
    }
    
    /**
     * 执行优化过程
     * 使用梯度下降算法迭代优化所有滤波器参数
     */
    void optimize() {
        std::cout << "Initializing filters..." << std::endl;
        initializeFilters();  // 初始化滤波器参数
        
        std::cout << "Starting optimization..." << std::endl;
        
        double prev_loss = calculateLoss();
        std::cout << "Initial loss: " << prev_loss << " dB" << std::endl;
        
        // 梯度下降主循环
        for (int iteration = 0; iteration < max_iterations; ++iteration) {
            // 计算梯度并更新参数
            updateParameters();
            
            double current_loss = calculateLoss();
            
            // 每100次迭代输出一次进度
            if (iteration % 100 == 0) {
                std::cout << "Iteration " << iteration << ", Loss: " << current_loss << " dB" << std::endl;
            }
            
            // 检查是否收敛
            if (std::abs(prev_loss - current_loss) < convergence_threshold) {
                std::cout << "Converged at iteration " << iteration << std::endl;
                break;
            }
            
            prev_loss = current_loss;
        }
        
        final_loss = calculateLoss();
        std::cout << "Final loss: " << final_loss << " dB" << std::endl;
    }
    
    /**
     * 获取优化后的滤波器数组
     * @return 优化后的PEQ滤波器数组副本
     */
    std::vector<PeakingFilter> getFilters() const {
        return filters;
    }
    
    /**
     * 获取应用EQ后的频率响应
     * @return 原始响应叠加所有滤波器效果后的频率响应
     */
    std::vector<double> getEQdResponse() const {
        std::vector<double> eq_response = original.magnitudes;
        
        // 应用所有滤波器的效果
        for (const auto& filter : filters) {
            const auto& filter_response = filter.getFrequencyResponse();
            for (size_t i = 0; i < eq_response.size(); ++i) {
                eq_response[i] += filter_response[i];  // 叠加滤波器响应
            }
        }
        
        return eq_response;
    }
    
    /**
     * 获取最终优化损失值
     * @return 优化完成后的均方根误差值
     */
    double getFinalLoss() const {
        return final_loss;
    }
    
private:
    /**
     * 初始化滤波器参数
     * 基于频段优先级智能分配滤波器数量和参数

     */
    void initializeFilters() {
        std::vector<double> remaining_target = target_diff;
        
        // 根据频段优先级分配滤波器数量
        int total_filters = filters.size();
        int low_freq_filters = static_cast<int>(total_filters * 0.5);    // 50%给4kHz以下// 
        int high_freq_filters = total_filters - low_freq_filters; 
        
        int filter_index = 0;
        
        // 为4kHz以下频段分配滤波器
        for (int i = 0; i < low_freq_filters && filter_index < total_filters; ++i, ++filter_index) {
            initializeFilterForFreqRange(filters[filter_index], remaining_target, 20.0, 4000.0);
            subtractFilterResponse(filters[filter_index], remaining_target);
        }

        
        // 为4kHz以上频段分配滤波器
        for (int i = 0; i < high_freq_filters && filter_index < total_filters; ++i, ++filter_index) {
            initializeFilterForFreqRange(filters[filter_index], remaining_target, 4000.0, 20000.0);
            subtractFilterResponse(filters[filter_index], remaining_target);
        }
        
        // 如果还有剩余滤波器，使用原有策略处理剩余误差
        while (filter_index < total_filters) {
            filters[filter_index].initializeFromTarget(remaining_target);
            subtractFilterResponse(filters[filter_index], remaining_target);
            filter_index++;
        }
    }
    
    /**
     * 为指定频率范围初始化滤波器
     * @param filter 要初始化的滤波器
     * @param target_response 目标响应
     * @param freq_min 频率范围下限
     * @param freq_max 频率范围上限
     */
    void initializeFilterForFreqRange(PeakingFilter& filter, const std::vector<double>& target_response, 
                                     double freq_min, double freq_max) {
        if (target_response.size() != target.frequencies.size()) {
            return;
        }
        
        // 在指定频率范围内寻找最大偏差
        double max_deviation = 0.0;
        size_t max_index = 0;
        bool found_in_range = false;
        
        for (size_t i = 0; i < target_response.size(); ++i) {
            double freq = target.frequencies[i];
            if (freq >= freq_min && freq <= freq_max) {
                double deviation = std::abs(target_response[i]);
                if (deviation > max_deviation) {
                    max_deviation = deviation;
                    max_index = i;
                    found_in_range = true;
                }
            }
        }
        
        if (found_in_range && max_deviation > 0.1) {
            double fc = target.frequencies[max_index];
            double gain = target_response[max_index];
            
            // 在指定频率范围内估算Q值
            double half_gain = gain * 0.7071067811;
            size_t left_index = max_index;
            size_t right_index = max_index;
            
            // 向左寻找半增益点
            while (left_index > 0 && target.frequencies[left_index] >= freq_min && 
                   std::abs(target_response[left_index]) > std::abs(half_gain)) {
                left_index--;
            }
            
            // 向右寻找半增益点
            while (right_index < target_response.size() - 1 && target.frequencies[right_index] <= freq_max && 
                   std::abs(target_response[right_index]) > std::abs(half_gain)) {
                right_index++;
            }
            
            double q = 1.0;
            if (right_index > left_index) {
                double bandwidth = target.frequencies[right_index] - target.frequencies[left_index];
                if (bandwidth > 0) {
                    q = fc / bandwidth;
                    q = std::max(filter.getMinQ(), std::min(filter.getMaxQ(), q));
                }
            }
            
            filter.setParameters(fc, q, gain);
        } else {
            // 如果在指定范围内没有找到显著偏差，使用范围中心频率
            double center_freq = (freq_min + freq_max) / 2.0;
            filter.setParameters(center_freq, 1.0, 0.0);
        }
    }
    
    /**
     * 从剩余目标中减去滤波器的贡献
     * @param filter 滤波器
     * @param remaining_target 剩余目标响应
     */
    void subtractFilterResponse(const PeakingFilter& filter, std::vector<double>& remaining_target) {
        const auto& filter_response = filter.getFrequencyResponse();
        for (size_t i = 0; i < remaining_target.size(); ++i) {
            remaining_target[i] -= filter_response[i];
        }
    }
    
    /**
     * 计算当前配置的损失函数值
     * 使用均方根误差(RMSE)衡量当前响应与目标响应的差异
     * @return 均方根误差值（dB）
     */
    double calculateLoss() const {
        std::vector<double> current_response = getEQdResponse();  // 获取当前EQ后的响应
        double weighted_sum_squared_error = 0.0;
        double total_weight = 0.0;

        // 计算所有频率点的加权平方误差和
        for (size_t i = 0; i < current_response.size(); ++i) {
            double freq = target.frequencies[i];
            double error = target.magnitudes[i] - current_response[i];  // 计算误差
            double weight = 1.0;

            if (freq < 4000.0) {
                weight = 3.0;  // 4kHz以下最高优先级
            } else if (freq >= 4000.0 && freq < 10000.0) {
                weight = 1.5;  // 4kHz-10kHz次之
            } else {
                weight = 0.5;  // 10kHz以上最低
            }

            weighted_sum_squared_error += error * error * weight;
            total_weight += weight;
        }

        if (total_weight == 0.0) {
            return 0.0;
        }

        // 返回加权均方根误差
        return std::sqrt(weighted_sum_squared_error / total_weight);
    }
    
    /**
     * 更新所有滤波器的参数
     * 使用数值微分计算梯度，然后应用梯度下降更新规则
     */
    void updateParameters() {
        const double epsilon = 1e-5;  // 数值微分的小步长
        
        // 对每个滤波器进行参数更新
        for (auto& filter : filters) {
            // 计算三个参数（中心频率、Q值、增益）的梯度
            double grad_fc = calculateGradient(filter, 0, epsilon);    // 中心频率梯度
            double grad_q = calculateGradient(filter, 1, epsilon);     // Q值梯度
            double grad_gain = calculateGradient(filter, 2, epsilon);  // 增益梯度
            
            // 使用梯度下降更新参数（负梯度方向）
            double new_fc = filter.getFc() - learning_rate * grad_fc * filter.getFc() * 0.1;
            double new_q = filter.getQ() - learning_rate * grad_q * 0.1;
            double new_gain = filter.getGain() - learning_rate * grad_gain;
            
            // 应用新参数到滤波器
            filter.setParameters(new_fc, new_q, new_gain);
        }
    }
    
    /**
     * 计算指定参数的数值梯度
     * 使用有限差分方法近似计算损失函数对参数的偏导数
     * @param filter 要计算梯度的滤波器
     * @param param_type 参数类型（0=中心频率, 1=Q值, 2=增益）
     * @param epsilon 微分步长
     * @return 该参数的梯度值
     */
    double calculateGradient(PeakingFilter& filter, int param_type, double epsilon) {
        // 保存原始参数值
        double orig_fc = filter.getFc();
        double orig_q = filter.getQ();
        double orig_gain = filter.getGain();

        double loss_plus = 0.0;
        double loss_minus = 0.0;

        // ----------- 正向扰动 -----------
        switch (param_type) {
        case 0: // 中心频率
            filter.setFc(orig_fc + epsilon * orig_fc);
            break;
        case 1: // Q值
            filter.setQ(orig_q + epsilon);
            break;
        case 2: // 增益
            filter.setGain(orig_gain + epsilon);
            break;
        }
        loss_plus = calculateLoss();

        // 恢复原始值
        filter.setParameters(orig_fc, orig_q, orig_gain);

        // ----------- 反向扰动 -----------
        switch (param_type) {
        case 0: // 中心频率
            filter.setFc(orig_fc - epsilon * orig_fc);
            break;
        case 1: // Q值
            filter.setQ(orig_q - epsilon);
            break;
        case 2: // 增益
            filter.setGain(orig_gain - epsilon);
            break;
        }
        loss_minus = calculateLoss();

        // 恢复原始值
        filter.setParameters(orig_fc, orig_q, orig_gain);

        // ----------- 中心差分计算梯度 -----------
        double gradient = 0.0;
        switch (param_type) {
        case 0: // 中心频率的梯度
            gradient = (loss_plus - loss_minus) / (2.0 * epsilon * orig_fc);
            break;
        case 1: // Q值的梯度
            gradient = (loss_plus - loss_minus) / (2.0 * epsilon);
            break;
        case 2: // 增益的梯度
            gradient = (loss_plus - loss_minus) / (2.0 * epsilon);
            break;
        }

        return gradient;
    }


};

#endif // OPTIMIZER_H