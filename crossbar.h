//
// Created by root on 22-10-25. //from gpusim
//

#ifndef FLEX_GPUSIM_CROSSBAR_H
#define FLEX_GPUSIM_CROSSBAR_H

#include <iostream>
#include <map>
#include <queue>
#include <vector>
#include "crossbar_latency_queue.h"

class LocalInterconnect;

enum Interconnect_type { REQ_NET = 0, REPLY_NET = 1 };

enum Arbiteration_type { NAIVE_RR = 0 };

struct inct_config {
    // config for local interconnect
    unsigned in_buffer_limit;
    unsigned out_buffer_limit;
    unsigned subnets;
    Arbiteration_type arbiter_algo;
};
//
//struct Packet {
//    Packet(void* m_data, unsigned m_output_deviceID) {
//        data = m_data;
//        output_deviceID = m_output_deviceID;
//    }
//    void* data;
//    unsigned output_deviceID;
//    std::queue<int> path;
//};

class xbar_router {
public:
    xbar_router(unsigned router_id, enum Interconnect_type m_type,
                unsigned n_shader, unsigned n_mem, unsigned gpm_id, unsigned gpm_num,
                const struct inct_config& m_localinct_config,
                std::vector<std::queue<Packet>> &in_buffers,
                std::vector<std::queue<Packet>> &out_buffers_0,
                std::vector<std::queue<Packet>> &out_buffers_1,
                std::vector<std::queue<Packet>> &out_buffers_2,
                std::vector<std::queue<Packet>> &out_buffers_3);
    ~xbar_router();
    void Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
    void* Pop(unsigned ouput_deviceID);
    void Advance();

    bool Busy() const;
    bool Has_Buffer_In(unsigned input_deviceID, unsigned size);
    bool Has_Buffer_Out(unsigned output_deviceID, unsigned size);
//    int get_dst_GPM(unsigned output_deviceID); // -> int dst_GPM
//    int get_next_GPM(int dst_GPM); //2->last; 3->next;
    void get_path(int output_deviceID, Packet &packet);
//    void init_buffers(std::vector<std::queue<Packet>>& in_buffers,
//                      std::vector<std::queue<Packet>>& out_buffers_0,
//                      std::vector<std::queue<Packet>>& out_buffers_1,
//                      std::vector<std::queue<Packet>>& out_buffers_2,
//                      std::vector<std::queue<Packet>>& out_buffers_3);
private:
    void RR_Advance();

//    struct Packet {
//        Packet(void* m_data, unsigned m_output_deviceID) {
//            data = m_data;
//            output_deviceID = m_output_deviceID;
//        }
//        void* data;
//        unsigned output_deviceID;
//        std::queue<int> path;
//    };
    std::vector<std::queue<Packet>>& _in_buffers;
    std::vector<std::queue<Packet>>& _out_buffers_0;
    std::vector<std::queue<Packet>>& _out_buffers_1;
    std::vector<std::queue<Packet>>& _out_buffers_2;
    std::vector<std::queue<Packet>>& _out_buffers_3;
    unsigned _n_shader, _n_mem, total_nodes;
    unsigned m_gpm_num, gpm_n_shader, gpm_n_mem;
    unsigned in_buffer_limit, out_buffer_limit;
    unsigned next_node_id;       // used for RR arbit
    unsigned m_id;
    unsigned m_gpm_id;
    enum Interconnect_type router_type;
    unsigned active_in_buffers, active_out_buffers;
    Arbiteration_type arbit_type;

    friend class LocalInterconnect;

    unsigned new_total_nodes;
    unsigned connect_buffer_width;
    unsigned active_in_buffers_0, active_out_buffers_0;
    unsigned active_in_buffers_1, active_out_buffers_1;
    unsigned active_in_buffers_2, active_out_buffers_2;
    unsigned active_in_buffers_3, active_out_buffers_3;
};

class LocalInterconnect {
public:
    explicit LocalInterconnect(const struct inct_config& m_localinct_config);
    ~LocalInterconnect();
    static LocalInterconnect* New(const struct inct_config& m_inct_config);
    void CreateInterconnect(unsigned n_shader, unsigned n_mem, unsigned gpm_id, unsigned gpm_num);
    void CreateBuffers();

    // node side functions
    void Init();
    void Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
    void* Pop(unsigned ouput_deviceID);
    void Advance();
    bool Busy() const;
    bool HasBuffer(unsigned deviceID, unsigned int size) const;
    std::vector<xbar_router*> getNet()
    {
        return net;
    }
    std::vector<std::vector<std::queue<Packet> > > getInbuffersList() //减少调用这些接口
    {
        return in_buffers_list;
    }
    std::vector<std::vector<std::queue<Packet> > > getOutbuffersList()
    {
            return out_buffers_list;
    }
    bool in_buffers_list_full(int buffer_rank, int node_rank, int buffer_size); //判断是否已满,是返回true
    void in_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt);
    void in_buffers_list_pop(int buffer_rank, int node_rank,);
    Packet LocalInterconnect::in_buffers_list_probe(int buffer_rank, int node_rank,;
    bool in_buffers_list_empty(int buffer_rank, int node_rank,); //判断是否为空,空则返回true
    bool out_buffers_list_full(int buffer_rank, int node_rank,, int buffer_size);
    void out_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt);
    void out_buffers_list_pop(int buffer_rank, int node_rank,);
    Packet out_buffers_list_probe(int buffer_rank, int node_rank);
    bool out_buffers_list_empty(int buffer_rank, int node_rank,);


protected:
    const inct_config& m_inct_config;
    unsigned n_shader, n_mem;
    unsigned connect_buffer_width;
    unsigned gpm_id, gpm_num;
    unsigned n_subnets;
    std::vector<xbar_router*> net;
    std::vector<std::vector<std::queue<Packet>>> in_buffers_list;
    std::vector<std::vector<std::queue<Packet>>> out_buffers_list;
};

class MCM_icnt {
public:
    MCM_icnt(inct_config& g_icnt_config, unsigned n_shader, unsigned n_mem, unsigned gpm_num, std::map<std::string, int>
            & crossbar_config) : m_inct_config(g_icnt_config), n_shader(n_shader), n_mem(n_mem), gpm_num(gpm_num) {
        n_subnets = m_inct_config.subnets;
        m_icnts.resize(gpm_num);
        for (int i = 0; i < gpm_num; i++) { //初始化
            m_icnts[i] = LocalInterconnect::New(m_inct_config);
            m_icnts[i]->CreateInterconnect(n_shader, n_mem, i, gpm_num);
        }
        m_icnt_latency_queues.resize(2);
        m_icnt_latency_queues[0].resize(gpm_num);
        m_icnt_latency_queues[1].resize(gpm_num);
        for (int i = 0; i < gpm_num; i++)
        {
            m_icnt_latency_queues[i][0] = new crossbar_latency_queue(crossbar_config, n_shader, n_mem);
            m_icnt_latency_queues[i][1] = new crossbar_latency_queue(crossbar_config, n_shader, n_mem);
        }
    }
    // 必须通过参数列表初始化 //const&
    //void Init();
    void icnt_cycle();
    void icnt_connect_cycle();
    bool HasBuffer(unsigned deviceID, unsigned int size) const;
//    bool Busy() const; //这个不道有啥用先不管


    // 这部分张翼翔同志负责（暂定）
    void Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
    void* Pop(unsigned output_deviceID); //开始修改

protected:
    std::vector<LocalInterconnect*> m_icnts;
    std::vector<std::vector<crossbar_latency_queue*>> m_icnt_latency_queues; //0:gpm0<->gpm1, 1:gpm1<->gpm2, 以此类推
    const inct_config& m_inct_config;
    unsigned n_shader, n_mem;
    unsigned n_subnets;
    unsigned gpm_num;
};

#endif //FLEX_GPUSIM_CROSSBAR_H
