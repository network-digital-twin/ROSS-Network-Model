//
// Created by Nan on 2024/2/20.
//
#include "network.h"
#include <sys/stat.h>
#include <assert.h>

void switch_init_flow_stats(stats * st, int size);


void switch_init_stats(switch_state *s, tw_lp *lp) {

    s->stats = (stats *)malloc(sizeof(stats));
    s->stats->num_packets_recvd = 0;
    s->stats->num_packets_dropped = 0;
    s->stats->num_packets_dropped_TTL = 0;
    s->stats->num_packets_dropped_route = 0;
    s->stats->num_packets_sent = 0;
    s->stats->num_packets_gen = 0;
    s->stats->received = 0;
    s->stats->records_capacity = MAX_RECORDS;
#ifdef TRACE
    s->stats->records = (record *)malloc(sizeof(record) * s->stats->records_capacity);
#endif
    s->stats->events = 0;
    switch_init_flow_stats(s->stats, total_switches);
}


// TODO: use a hash table to store the flow stats
void switch_init_flow_stats(stats * st, int size) {
    
    st->flows = (flow_stat **)malloc(sizeof(flow_stat *) * size);
    st->num_flows = 0;
    st->flow_keys = (int *) malloc(sizeof(int) * size);

    // Initialize all pointers in the array to NULL and all keys to -1
    for (size_t i = 0; i < size; i++) {
        st->flows[i] = NULL;
        st->flow_keys[i] = -1;
    }
}

// Update the flow stats in MSG to ST, and record the previous flow stats of ST to MSG for reverse computation.
void switch_update_flow_stats(stats *st, tw_message *msg, tw_lp *lp) {
    int src_lpid = msg->packet.src;
    flow_stat *flow = st->flows[src_lpid];

    // If this flow is not reocreded yet, add a new entry with new memory allocation.
    if (flow == NULL) {
        st->flows[src_lpid] = (flow_stat *)malloc(sizeof(flow_stat));
        flow = st->flows[src_lpid];
         
        flow->count = 0;
        flow->avg_delay = 0;
        flow->jitter = 0;
        flow->completed_avg_hops = 0;
        flow->src_switch_id = msg->packet.src_switch;
        // flow->drop_count = 0;
        // flow->drop_avg_hops = 0;

        st->flow_keys[st->num_flows] = src_lpid;
        st->num_flows++;
    } else if (flow->count == 0) {  // also means not recoreded yet (memory allocated but no data, because of rollback or clearning after instrumentation sampling)
        int old_id = flow->src_switch_id;
        if(old_id !=-1 /* not being the default value */ && old_id != msg->packet.src_switch) {
            tw_error(TW_LOC, "ERROR: flow src_switch_id is not consistent: %d %ld\n", old_id, msg->packet.src_switch);
        }
        flow->src_switch_id = msg->packet.src_switch;
        st->flow_keys[st->num_flows] = src_lpid;
        st->num_flows++;
    }

    // Take a snapshot for reverse computation
    memcpy(&msg->flow_stat_snapshot, flow, sizeof(flow_stat));

    tw_stime delay = tw_now(lp) - msg->packet.send_time;
    tw_stime old_avg_delay = flow->avg_delay;
    flow->count++;
    // Welford's online algorithm for calculating variance
    flow->avg_delay += (delay - flow->avg_delay)/(flow->count);
    flow->jitter += ((delay - flow->avg_delay) * (delay - old_avg_delay) - flow->jitter) / flow->count;
    flow->completed_avg_hops += (TIME_TO_LIVE - msg->packet.TTL - flow->completed_avg_hops) / flow->count;
    // flow->drop_count;
    // flow->drop_avg_hops;
    if(flow->src_switch_id == -1) {
        print_message(msg);
        exit(8);
    }

}


void switch_update_flow_stats_RC(stats *st, const tw_message *msg, tw_lp *lp) {
    int src_lpid = msg->packet.src;
    flow_stat *flow = st->flows[src_lpid];
    // Here we do not free the memory, because it will be too costly.
    memcpy(flow, &msg->flow_stat_snapshot, sizeof(flow_stat));
    
    if(flow->count == 0) {
        st->num_flows--;
        st->flow_keys[st->num_flows] = -1;
    }
}



void switch_update_stats(stats *st, unsigned long pid, double delay, unsigned char drop) {
#ifdef TRACE
    unsigned long long index = st->num_packets_recvd + st->num_packets_dropped;
    if(index + 1 >= st->records_capacity) {
        st->records_capacity *= 2;
        st->records = (record *)realloc(st->records, sizeof(record) * st->records_capacity);
        if(st->records == NULL) {
            printf("Error: realloc failed in stats.c\n");
            exit(9);
        }
    }
    st->records[index].pid = pid;
    st->records[index].delay = delay;
    st->records[index].drop = drop;
#endif
    if(drop) {
        st->num_packets_dropped++;
    } else {
        st->num_packets_recvd++;
    }
}

void switch_update_stats_reverse(stats *st, unsigned char drop) {
    // TODO: notice here we do not reverse the memory allocation, because it will be too costly.
#ifdef TRACE
    unsigned long long index = st->num_packets_recvd + st->num_packets_dropped - 1;
#endif
    if (drop) {
        st->num_packets_dropped--;
    } else {
        st->num_packets_recvd--;
    }
#ifdef TRACE
    st->records[index].pid = -1;
    st->records[index].delay = -1;
    st->records[index].drop = -1;
#endif
}

void switch_free_stats(switch_state *s) {
#ifdef TRACE
    free(s->stats->records);
#endif
    free(s->stats);
}


void print_switch_stats(const switch_state *s, tw_lp *lp) {
    if(g_port_stat_flag) {
        for (int i = 0; i < s->conf->num_ports; i++) {
            if(s->conf->ports[i].destNode == -1) {
                continue;
            }
            fprintf(node_out_file, "src_switch, dest_switch, n_pkt_sent, src_bw, load: %d, %d, %lld, %f, %f\n", 
                s->conf->id, // this switch
                s->conf->ports[i].destNode, // target switch
                s->port_stats[i].num_packets_sent, // number of packets sent
                (double)s->conf->ports[i].bw / 1e9, // bandwidth
                s->port_stats[i].num_packets_sent * g_packet_size * 8 / g_tw_ts_end / ((double)s->conf->ports[i].bw / 1e9)  // load
            );
            fflush(node_out_file);
            assert(s->conf->ports[i].id == i);
        }
    }
    
}

void write_switch_stats_to_file(const switch_state *s, tw_lp *lp) {// Write the statistics to a file
    char str[150];
    char filename[25];
    char str_header[150];
    char str_script[150];
    sprintf(filename, "%lu.csv", lp->gid);
    strcpy(str, out_dir);
    strcat(str, "/raw/");
    strcat(str, filename);
    strcpy(str_header, out_dir);
    strcat(str_header, "/received_header.txt");
    strcpy(str_script, out_dir);
    strcat(str_script, "/prepare.sh"); // scripts for gathering raw data together


    FILE *fptr;
    fptr = fopen(str, "a");

    if(fptr == NULL) {
        fclose(fptr);
        exit(10);
    }

    if(lp->gid == 0) {
        FILE *fptr_header;
        fptr_header = fopen(str_header, "w");
        fprintf(fptr_header, "pid, delay, drop\n");
        fclose(fptr_header);

        fptr_header = fopen(str_script, "w");
        fprintf(fptr_header, "cat ./raw/*.csv > received.csv\n");
        fclose(fptr_header);
        chmod(str_script, 0777);

    }

    for (unsigned long long i = 0; i < s->stats->num_packets_recvd + s->stats->num_packets_dropped; ++i) {
        fprintf(fptr, "%lu,%f,%d\n", s->stats->records[i].pid, s->stats->records[i].delay, s->stats->records[i].drop);
    }

    // TODO: use MPI to gather all the data to rank 0 and write to file
    fclose(fptr);

}

void print_flow_stat(flow_stat *f) {
    printf("src_switch_id: %d. avg_delay: %f. jitter: %f. count: %d. completed_avg_hops: %f.\n", 
        f->src_switch_id,
        f->avg_delay,
        f->jitter,
        f->count,
        f->completed_avg_hops
        );
}