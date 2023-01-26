//
// Created by root on 22-10-25. //from gpu-sim
//

#include "crossbar.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

#include "mem_fetch.h"

xbar_router::xbar_router(unsigned router_id, enum Interconnect_type m_type,
                         unsigned n_shader, unsigned n_mem,  unsigned gpm_id, unsigned gpm_num,
                         const struct inct_config& m_localinct_config,
                         std::vector<std::queue<Packet>> &in_buffers,
                         std::vector<std::queue<Packet>> &out_buffers_0,
                         std::vector<std::queue<Packet>> &out_buffers_1,
                         std::vector<std::queue<Packet>> &out_buffers_2,
                         std::vector<std::queue<Packet>> &out_buffers_3) :
        _in_buffers(in_buffers), _out_buffers_0(out_buffers_0), _out_buffers_1(out_buffers_1),
        _out_buffers_2(out_buffers_2), _out_buffers_3(out_buffers_3) {
    m_id = router_id;
    router_type = m_type;
    _n_mem = n_mem;
    _n_shader = n_shader;
    total_nodes = n_shader + n_mem;
    m_gpm_num = gpm_num;
    m_gpm_id = gpm_id;
    gpm_n_shader = _n_shader / m_gpm_num;
    gpm_n_mem = _n_mem / m_gpm_num;
    new_total_nodes = gpm_n_shader * gpm_n_mem;
    in_buffer_limit = m_localinct_config.in_buffer_limit;
    out_buffer_limit = m_localinct_config.out_buffer_limit;
    arbit_type = m_localinct_config.arbiter_algo;
    next_node_id = 0;
    if (m_type == REQ_NET) {
        active_in_buffers = n_shader;
        active_out_buffers = n_mem;
    } else if (m_type == REPLY_NET) {
        active_in_buffers = n_mem;
        active_out_buffers = n_shader;
    }

}

xbar_router::~xbar_router() {}

//void xbar_router::init_buffers(std::vector<std::queue<Packet>> &in_buffers,
//                               std::vector<std::queue<Packet>> &out_buffers_0,
//                               std::vector<std::queue<Packet>> &out_buffers_1,
//                               std::vector<std::queue<Packet>> &out_buffers_2,
//                               std::vector<std::queue<Packet>> &out_buffers_3) {
//    _in_buffers = in_buffers;
//    _out_buffers_0 = out_buffers_0;
//    _out_buffers_1 = out_buffers_1;
//    _out_buffers_2 = out_buffers_2;
//    _out_buffers_3 = out_buffers_3;
//}

void xbar_router::Push(unsigned input_deviceID, unsigned output_deviceID,
                       void* data, unsigned int size) {
    _in_buffers[input_deviceID].push(Packet(data, output_deviceID));
}

void* xbar_router::Pop(unsigned output_deviceID) {
    void* data = NULL;
    unsigned gpm_rank;
    int rank_in_gpm;
    if (output_deviceID < _n_shader) {
        //subnet = 0;
        rank_in_gpm = (output_deviceID % (_n_shader / m_gpm_num));
        if (!_out_buffers_0[rank_in_gpm].empty()) {
            data = _out_buffers_0[rank_in_gpm].front().data;
            _out_buffers_0[rank_in_gpm].pop();
        }
    }
    else {
        //subnet = 1;
        rank_in_gpm = ((output_deviceID - _n_shader) % (_n_mem / m_gpm_num));
        if (!_out_buffers_1[rank_in_gpm].empty()) {
            data = _out_buffers_1[rank_in_gpm].front().data;
            _out_buffers_1[rank_in_gpm].pop();
        }
    }
    return data;
}

bool xbar_router::Has_Buffer_In(unsigned input_deviceID, unsigned size) {
    bool has_buffer =
            (_in_buffers[input_deviceID].size() + size <= in_buffer_limit);
    return has_buffer;
}

bool xbar_router::Has_Buffer_Out(unsigned output_deviceID, unsigned size) {
    unsigned rank_in_gpm;
    if (output_deviceID < _n_shader) {
        //subnet = 0;
        rank_in_gpm = (output_deviceID % (_n_shader / m_gpm_num));
    }
    else {
        //subnet = 1;
        rank_in_gpm = ((output_deviceID - _n_shader) % (_n_mem / m_gpm_num));
    }
    return (_out_buffers_0[output_deviceID].size() + size <= out_buffer_limit);
}

void xbar_router::Advance() {
    if (arbit_type == NAIVE_RR)
        RR_Advance();
    else
       abort();
}

void xbar_router::RR_Advance() {
    bool active = false;
    std::vector<bool> issued(total_nodes, false);
    unsigned conflict_sub = 0;
    unsigned reqs = 0;

    for (unsigned i = 0; i < total_nodes; ++i) {
        unsigned node_id = (i + next_node_id) % total_nodes;

        if (!_in_buffers[node_id].empty()) {
            active = true;
            Packet _packet = _in_buffers[node_id].front();

            if (Has_Buffer_Out(_packet.output_deviceID, 1)) {
                if (!issued[_packet.output_deviceID]) {
//                    out_buffers[_packet.output_deviceID].push(_packet);
                    _in_buffers[node_id].pop();
                    issued[_packet.output_deviceID] = true;
                    reqs++;
                } else
                    conflict_sub++;
            } else {
                if (issued[_packet.output_deviceID]) conflict_sub++;
            }
        }
    }
    next_node_id = (++next_node_id % total_nodes);
}

bool xbar_router::Busy() const {
    for (unsigned i = 0; i < total_nodes; ++i) {
        if (!_in_buffers[i].empty()) return true;
        if (!_out_buffers_0[i].empty()) return true;
        if (!_out_buffers_1[i].empty()) return true;
    }
    return false;
}

void xbar_router::get_path(int output_deviceID, Packet &packet) {
    if (m_gpm_id == 0) {
        if (output_deviceID >= 0+gpm_n_shader*0 && output_deviceID < gpm_n_shader*0+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*0+0 && output_deviceID < _n_shader+gpm_n_mem*0+gpm_n_mem) {
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*1 && output_deviceID < gpm_n_shader*1+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*1+0 && output_deviceID < _n_shader+gpm_n_mem*1+gpm_n_mem) {
            packet.path.push(1);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*2 && output_deviceID < gpm_n_shader*2+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*2+0 && output_deviceID < _n_shader+gpm_n_mem*2+gpm_n_mem) {
            packet.path.push(1);
            packet.path.push(2);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*3 && output_deviceID < gpm_n_shader*3+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*3+0 && output_deviceID < _n_shader+gpm_n_mem*3+gpm_n_mem) {
            packet.path.push(3);
            return;
        }
    }
    else if (m_gpm_id == 1) {
        if (output_deviceID >= 0+gpm_n_shader*0 && output_deviceID < gpm_n_shader*0+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*0+0 && output_deviceID < _n_shader+gpm_n_mem*0+gpm_n_mem) {
            packet.path.push(0);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*1 && output_deviceID < gpm_n_shader*1+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*1+0 && output_deviceID < _n_shader+gpm_n_mem*1+gpm_n_mem) {
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*2 && output_deviceID < gpm_n_shader*2+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*2+0 && output_deviceID < _n_shader+gpm_n_mem*2+gpm_n_mem) {
            packet.path.push(2);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*3 && output_deviceID < gpm_n_shader*3+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*3+0 && output_deviceID < _n_shader+gpm_n_mem*3+gpm_n_mem) {
            packet.path.push(2);
            packet.path.push(3);
            return;
        }
    }
    else if (m_gpm_id == 2) {
        if (output_deviceID >= 0+gpm_n_shader*0 && output_deviceID < gpm_n_shader*0+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*0+0 && output_deviceID < _n_shader+gpm_n_mem*0+gpm_n_mem) {
            packet.path.push(3);
            packet.path.push(0);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*1 && output_deviceID < gpm_n_shader*1+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*1+0 && output_deviceID < _n_shader+gpm_n_mem*1+gpm_n_mem) {
            packet.path.push(1);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*2 && output_deviceID < gpm_n_shader*2+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*2+0 && output_deviceID < _n_shader+gpm_n_mem*2+gpm_n_mem) {
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*3 && output_deviceID < gpm_n_shader*3+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*3+0 && output_deviceID < _n_shader+gpm_n_mem*3+gpm_n_mem) {
            packet.path.push(3);
            return;
        }
    }
    else if (m_gpm_id == 3) {
        if (output_deviceID >= 0+gpm_n_shader*0 && output_deviceID < gpm_n_shader*0+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*0+0 && output_deviceID < _n_shader+gpm_n_mem*0+gpm_n_mem) {
            packet.path.push(0);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*1 && output_deviceID < gpm_n_shader*1+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*1+0 && output_deviceID < _n_shader+gpm_n_mem*1+gpm_n_mem) {
            packet.path.push(0);
            packet.path.push(1);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*2 && output_deviceID < gpm_n_shader*2+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*2+0 && output_deviceID < _n_shader+gpm_n_mem*2+gpm_n_mem) {
            packet.path.push(2);
            return;
        }
        if (output_deviceID >= 0+gpm_n_shader*3 && output_deviceID < gpm_n_shader*3+gpm_n_shader ||
            output_deviceID >= _n_shader+gpm_n_mem*3+0 && output_deviceID < _n_shader+gpm_n_mem*3+gpm_n_mem) {
            return;
        }
    }
}

// assume all the packets are one flit
#define LOCAL_INCT_FLIT_SIZE 40

LocalInterconnect* LocalInterconnect::New(
        const struct inct_config& m_localinct_config) {
    auto* icnt_interface = new LocalInterconnect(m_localinct_config);

    return icnt_interface;
}

LocalInterconnect::LocalInterconnect(
        const struct inct_config& m_localinct_config)
        : m_inct_config(m_localinct_config) {
    n_shader = 0;
    n_mem = 0;
    gpm_num = 0;
    n_subnets = m_localinct_config.subnets; //初始化设置，两个
}

LocalInterconnect::~LocalInterconnect() {
    for (unsigned i = 0; i < m_inct_config.subnets; ++i) {
        delete net[i];
    }
}

void LocalInterconnect::CreateInterconnect(unsigned m_n_shader,
                                           unsigned m_n_mem, unsigned m_gpm_id, unsigned m_gpm_num) {
    n_shader = m_n_shader;
    n_mem = m_n_mem;
    gpm_num = m_gpm_num;
    gpm_id = m_gpm_id;

    CreateBuffers();

    net.resize(n_subnets);
    net[0] = new xbar_router(0, static_cast<Interconnect_type>(0), m_n_shader,
                             m_n_mem, gpm_id, gpm_num, m_inct_config, in_buffers_list[0],
                             out_buffers_list[0], out_buffers_list[1],
                             out_buffers_list[2], out_buffers_list[3]);
    net[1] = new xbar_router(1, static_cast<Interconnect_type>(1), m_n_shader,
                             m_n_mem, gpm_id, gpm_num, m_inct_config, in_buffers_list[1],
                             out_buffers_list[0], out_buffers_list[1],
                             out_buffers_list[2], out_buffers_list[3]);
//    net[0]->init_buffers(in_buffers_list[0],
//                         out_buffers_list[0], out_buffers_list[1],
//                         out_buffers_list[2], out_buffers_list[3]);
//    net[1]->init_buffers(in_buffers_list[1],
//                         out_buffers_list[0], out_buffers_list[1],
//                         out_buffers_list[2], out_buffers_list[3]);
}

void LocalInterconnect::CreateBuffers() {
    in_buffers_list.resize(4);
    std::vector<std::queue<Packet>> in_buffers_0;
    in_buffers_0.resize(n_shader/gpm_num);
    in_buffers_list.push_back(in_buffers_0);
    std::vector<std::queue<Packet>> in_buffers_1;
    in_buffers_1.resize(n_mem/gpm_num);
    in_buffers_list.push_back(in_buffers_1);
    std::vector<std::queue<Packet>> in_buffers_2;
    in_buffers_2.resize(connect_buffer_width);
    in_buffers_list.push_back(in_buffers_2);
    std::vector<std::queue<Packet>> in_buffers_3;
    in_buffers_3.resize(connect_buffer_width);
    in_buffers_list.push_back(in_buffers_3);

    out_buffers_list.resize(4);
    std::vector<std::queue<Packet>> out_buffers_0;
    out_buffers_0.resize(n_shader/gpm_num);
    out_buffers_list.push_back(out_buffers_0);
    std::vector<std::queue<Packet>> out_buffers_1;
    out_buffers_1.resize(n_mem/gpm_num);
    out_buffers_list.push_back(out_buffers_1);
    std::vector<std::queue<Packet>> out_buffers_2;
    out_buffers_2.resize(connect_buffer_width);
    out_buffers_list.push_back(out_buffers_2);
    std::vector<std::queue<Packet>> out_buffers_3;
    out_buffers_3.resize(connect_buffer_width);
    out_buffers_list.push_back(out_buffers_3);
}

void LocalInterconnect::Init() {
    // empty
    // there is nothing to do
    // and now

}

void LocalInterconnect::Push(unsigned input_deviceID, unsigned output_deviceID,
                             void* data, unsigned int size) {
    unsigned subnet;
    if (n_subnets == 1) {
        subnet = 0;
    } else {
        if (input_deviceID < n_shader) {
            subnet = 0;
        } else {
            subnet = 1;
        }
    }
    net[subnet]->Push(input_deviceID, output_deviceID, data, size);
}

void* LocalInterconnect::Pop(unsigned ouput_deviceID) { //这里就不用改了
    // 0-_n_shader-1 indicates reply(network 1), otherwise request(network 0)
    int subnet = 0;
    if (ouput_deviceID < n_shader) subnet = 1;

    return net[subnet]->Pop(ouput_deviceID);
}

void LocalInterconnect::Advance() {
    for (unsigned i = 0; i < n_subnets; ++i) {
        net[i]->Advance();
    }
}

bool LocalInterconnect::Busy() const {
    for (unsigned i = 0; i < n_subnets; ++i) {
        if (net[i]->Busy()) return true;
    }
    return false;
}

bool LocalInterconnect::HasBuffer(unsigned deviceID, unsigned int size) const {
    bool has_buffer = false;
    if ((n_subnets > 1) && deviceID >= n_shader)  // deviceID is memory node
        has_buffer = net[REPLY_NET]->Has_Buffer_In(deviceID, 1);
    else
        has_buffer = net[REQ_NET]->Has_Buffer_In(deviceID, 1);
    return has_buffer;
}


bool LocalInterconnect::in_buffers_list_full(int buffer_rank, int node_rank, int buffer_size) //判断是否已满,是返回true
{
    return in_buffers_list[buffer_rank][node_rank].size() >= buffer_size;
}
void LocalInterconnect::in_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt)
{
    in_buffers_list[buffer_rank][node_rank].push(cnt);
}
void LocalInterconnect::in_buffers_list_pop(int buffer_rank, int node_rank)
{
    return in_buffers_list[buffer_rank][node_rank].pop();
}

Packet LocalInterconnect::in_buffers_list_probe(int buffer_rank, int node_rank)
{
    return in_buffers_list[buffer_rank][node_rank].front();
}

bool LocalInterconnect::in_buffers_list_empty(int buffer_rank, int node_rank) //判断是否为空,空则返回true
{
    return in_buffers_list[buffer_rank][node_rank].empty();
}

bool LocalInterconnect::out_buffers_list_full(int buffer_rank, int node_rank, int buffer_size)
{
    return out_buffers_list[buffer_rank][node_rank].size() >= buffer_size;
}
void LocalInterconnect::out_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt)
{
    out_buffers_list[buffer_rank][node_rank].push(cnt);
}
void LocalInterconnect::out_buffers_list_pop(int buffer_rank, int node_rank)
{
    return out_buffers_list[buffer_rank][node_rank].pop();
}
Packet LocalInterconnect::out_buffers_list_probe(int buffer_rank, int node_rank)
{
    return out_buffers_list[buffer_rank][node_rank].front();
}
bool LocalInterconnect::out_buffers_list_empty(int buffer_rank, int node_rank)
{
    return out_buffers_list[buffer_rank][node_rank].empty();
}



void MCM_icnt::Push(unsigned int input_deviceID, unsigned int output_deviceID, void *data, unsigned int size) {
    //unsigned subnet;
    unsigned gpm_rank;
    if (input_deviceID < n_shader)
    {
        //subnet = 0;
        gpm_rank = (input_deviceID / (n_shader / gpm_num));
    } else {
        //subnet = 1;
        gpm_rank = ((input_deviceID - n_shader) / (n_mem / gpm_num));
    }
    m_icnts[gpm_rank]->Push(input_deviceID, output_deviceID, data, size);
}

void *MCM_icnt::Pop(unsigned int output_deviceID) {
    unsigned gpm_rank;
    if (output_deviceID < n_shader)
    {
        //subnet = 0;
        gpm_rank = (output_deviceID / (n_shader / gpm_num));
    } else {
        //subnet = 1;
        gpm_rank = ((output_deviceID - n_shader) / (n_mem / gpm_num));
    }
    return m_icnts[gpm_rank]->Pop(output_deviceID);
}

bool MCM_icnt::HasBuffer(unsigned int deviceID, unsigned int size) const {
    return false;
}

void MCM_icnt::icnt_connect_cycle() {
    for (int i = 0; i < gpm_num; i++)
    {
        m_icnt_latency_queues[0][i]->crossbar_latency_queue_cycle(m_icnts[i], m_icnts[(i + 1) % gpm_num], 3, 2);
        m_icnt_latency_queues[1][i]->crossbar_latency_queue_cycle(m_icnts[(i + 1) % gpm_num], m_icnts[i], 2, 3); //in
        // out 互换,位置互换
        //0表示顺时针方向,
        // 1表示逆时针方向
    }
}

void MCM_icnt::icnt_cycle() {
    for (int i = 0; i <= gpm_num; i++)
    {
        m_icnts[i]->Advance(); //先内部运算
    }
    icnt_connect_cycle();//再传输数据
}
