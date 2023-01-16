//
// Created by 10791 on 2023/1/12.
//

#include <queue>
#include "crossbar_latency_queue.h"

void crossbar_latency_queue::crossbar_latency_queue_cycle(std::queue<Packet*>& out_buffers,
                                                          std::queue<Packet*>& next_in_buffers) { //暂且队列实现
    time++;//传参
    for (int i = 0; i < bank; ++i)
    {
        if (next_in_buffers.size() < buffer_size) {
            auto *mf = crossbar_latency_queues[i][0];//弹出 C++队列不好使 //front -> [0]
            //修改为
            if (mf) { //non-void insert //增加判断情况
                next_in_buffers.push(mf);
            } //处理有很多种
            crossbar_latency_queues[i][0] = nullptr; //最后弹出
        }
    }
    for (int i = 0; i < bank; ++i) { //形成队列，如果没有解决就一直等待
        for (int stage = 0; stage < latency - 1; ++stage) {//模拟移动 //不能爆了,很精妙
            if (crossbar_latency_queues[i][stage] == nullptr) {
                crossbar_latency_queues[i][stage] = crossbar_latency_queues[i][stage + 1];
                crossbar_latency_queues[i][stage + 1] = nullptr;
            }
        }
    }
    for (int i = 0; i < bank; ++i)
    {
        if (crossbar_latency_queues[i][latency - 1] == nullptr)
        {
            if (!out_buffers.empty()) {
                auto *mf = out_buffers.front();
                if (mf) {
                    crossbar_latency_queues[i].emplace_back(mf);
                    out_buffers.pop();
                    printf("time is %d arrived %d %d\n", time, *(int *) (mf->data), mf->output_deviceID);
                }
            }
        }
    }
}//先加config
//bp vectorAdd conv3d //周期不变
