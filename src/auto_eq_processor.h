#ifndef AUTO_EQ_PROCESSOR_H
#define AUTO_EQ_PROCESSOR_H

#include "frequency_response.h"
#include "optimizer.h"
#include "peq_filter.h"
#include <vector>
#include <string>
#include <stdexcept>

/**
 * @brief AutoEQ处理类，封装了从多条频响曲线生成目标曲线并计算PEQ滤波器的完整流程
 */
class AutoEqProcessor {
public:
    /**
     * @brief 处理函数，执行完整的AutoEQ流程
     *
     * @param original_response 原始频响曲线数据
     * @param target_response 目标频响曲线
     * @param num_filters 要优化的PEQ滤波器数量
     * @param eq_response_out 输出EQ后的频响曲线
     * @param aligned_target_response_out 输出对齐后的目标频响曲线
     * @return std::vector<PeakingFilter> 计算出的PEQ滤波器参数
     */
    static std::vector<PeakingFilter> process(
        const FrequencyResponse& original_response,
        const FrequencyResponse& target_response,
        int num_filters,
        FrequencyResponse& eq_response_out,
        FrequencyResponse& aligned_target_response_out
    ) {
        // 1. 复制响应以便修改
        FrequencyResponse original_copy = original_response;
        FrequencyResponse target_copy = target_response;

        // 2. 对齐原始和目标响应到相同的频率网格
        FrequencyResponse::alignFrequencyResponses(original_copy, target_copy);
        
        // 3. 在500Hz处对齐频响数据
        FrequencyResponse::alignFrequencyResponsesAtFreq(original_copy, target_copy, 500.0);

        // 4. 初始化PEQ滤波器
        std::vector<PeakingFilter> filters;
        std::vector<double> frequencies = original_copy.frequencies;
        for (int i = 0; i < num_filters; ++i) {
            filters.emplace_back(frequencies);
        }

        // 5. 创建并运行优化器
        PEQOptimizer optimizer(original_copy, target_copy, filters);
        optimizer.optimize();

        // 6. 获取优化后的滤波器并计算EQ后的响应
        std::vector<PeakingFilter> optimized_filters = optimizer.getFilters();
        std::vector<double> eq_magnitudes = optimizer.getEQdResponse();

        // 7. 设置输出参数
        aligned_target_response_out = target_copy;
        eq_response_out.frequencies = original_copy.frequencies;
        eq_response_out.magnitudes = eq_magnitudes;

        // 8. 返回优化后的滤波器
        return optimized_filters;
    }
};

#endif // AUTO_EQ_PROCESSOR_H