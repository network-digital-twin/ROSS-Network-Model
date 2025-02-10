//The C driver file for a ROSS model
//This file includes:
// - an initialization function for each LP type
// - a forward event function for each LP type
// - a reverse event function for each LP type
// - a finalization function for each LP type

//Includes
#include "network.h"
#include <string.h>
#include <assert.h>
#include "util/debug.h"

#define YELLOW_DROPPER_MAXTH(queue_size_bytes) floor(((queue_size_bytes) / 1400.0) * 0.6)
#define GREEN_DROPPER_MAXTH(queue_size_bytes) floor(((queue_size_bytes) / 1400.0) * 0.9)
#define PROBE_SWITCH_ID 1 // used for debugging the switch with the specific ID
#define PROBE_PACKET_ID 1 // used for debugging the packet with the specific ID
#define MIN_TIME_PRECISION 0.001 // in nano seconds

//-------------Switch stuff-------------

void switch_init_config(switch_state *s, tw_lp *lp)
{
    char *path = (char *) malloc(strlen(route_dir_path) + 50);
    sprintf(path, "%s/%lu.txt", route_dir_path, lp_id_to_switch_id(lp->gid));
    //printf("Switch %lu: %lu\n", lp->gid, lp_id_to_switch_id(lp->gid));
    s->conf = parseConfigFile(path);    
    free(path);

}

void switch_init_traffic_config(switch_state *s, tw_lp *lp)
{
    init_traffic_config_lp_main(s, lp);
}

void switch_init (switch_state *s, tw_lp *lp)
{
    printf("[DEBUG] node: %ld: switch_init() starts for lp %lu\n", g_tw_mynode, lp->gid);
    fflush(stdout);
    switch_init_config(s, lp);
    s->num_qos_levels = NUM_QOS_LEVEL;  // TODO: load dynamically from file
    s->traffic_gen_load = traffic_gen_load;
    const int num_qos_levels = s->num_qos_levels;
    switch_init_stats(s, lp);
    switch_init_traffic_config(s, lp);

    tw_lpid self = lp->gid;
    int num_ports = s->conf->num_ports;

    // init state data
    s->num_queues = num_qos_levels * num_ports;
    s->num_meters = num_qos_levels * num_ports;
    s->num_schedulers = num_ports;
    s->num_shapers = num_ports;
    s->num_ports = num_ports;
    s->bandwidths = (double *)malloc(sizeof(double) * s->num_ports);
    s->propagation_delays = (double *)malloc(sizeof(double) * s->num_ports);
    s->ports_available_time = (double *)malloc(sizeof(double) * s->num_ports);
    for(int i = 0; i < s->num_ports; i++) {
        s->bandwidths[i] = s->conf->ports[i].bw / 1000.0 / 1000.0 / 1000.0;
        s->propagation_delays[i] = propagation_delay;
        s->ports_available_time[i] = 0;
    }
    s->port_stats = (port_stats *)malloc(sizeof(port_stats) * s->num_ports);
    for(int i = 0; i < s->num_ports; i++) {
        s->port_stats[i].num_packets_recvd = 0;
        s->port_stats[i].num_packets_sent = 0;
    }

    /* Init routing table */
    // TODO: tidy the code, now there are too much redundancy.
    s->routing_table_size = s->conf->num_routes; // number of records in the routing table
    s->routing = s->conf->routes;


    /* Init meters */
    s->meter_list = (srTCM *)malloc(sizeof(srTCM) * s->num_meters);
    params_srTCM params = {.CIR=-1, .CBS=srTCM_CBS, .EBS=srTCM_EBS, .is_color_aware=0};
    for(int i = 0; i < s->num_ports; i++) {
        if(s->conf->ports[i].bw <= 0) {
            continue;
        }
        params.CIR = s->bandwidths[i] / s->num_qos_levels * 1000.0;
        for(int j = 0; j < s->num_qos_levels; j++) {
            srTCM_init(&(s->meter_list[i * s->num_qos_levels + j]), &params);
//            printf("index %d, CIR %f Mbps, bw %f Gbps\n", i * s->num_qos_levels + j, params.CIR, s->bandwidths[i]);
        }
    }

    /* Init qos queues */
    s->qos_queue_list = (queue_t *)malloc(sizeof(queue_t) * s->num_queues);
    assert(s->num_qos_levels == 3);
    for(int i = 0; i < s->num_ports; i++) {
        queue_init(&(s->qos_queue_list[i*3]  ), queue_capacity_0);
        queue_init(&(s->qos_queue_list[i*3+1]), queue_capacity_1);
        queue_init(&(s->qos_queue_list[i*3+2]), queue_capacity_2);
    }

    /* Init droppers */ // Each meter has two droppers
    s->dropper_list = (REDdropper *)malloc(sizeof(REDdropper) * s->num_queues * 2);
    for(int i = 0; i < s->num_queues; i++) {
        REDdropper_init(&(s->dropper_list[i * 2]), 0, YELLOW_DROPPER_MAXTH(s->qos_queue_list[i].max_size_in_bytes), 0, 0.002, &s->qos_queue_list[i]);
        REDdropper_init(&(s->dropper_list[i * 2 + 1]), 0, GREEN_DROPPER_MAXTH(s->qos_queue_list[i].max_size_in_bytes), 0, 0.002, &s->qos_queue_list[i]);
    }

    /* Init shapers */
    s->shaper_list = (token_bucket *)malloc(sizeof(token_bucket) * s->num_shapers);
    for(int i = 0; i < s->num_shapers; i++) {
         token_bucket_init(&(s->shaper_list[i]), 2*1400*8,  s->bandwidths[i], s->bandwidths[i]);
    }

    /* Init schedulers */
    // also specify the queues and shaper connected to each scheduler
    // Should be done after the initialization of queues and shapers
    s->scheduler_list = (sp_scheduler *)malloc(sizeof(sp_scheduler) * s->num_schedulers);
    int offset = 0;
    for(int i = 0; i < s->num_schedulers; i++) {
        sp_init(&(s->scheduler_list[i]), &(s->qos_queue_list[offset]), num_qos_levels, &(s->shaper_list[i]));
        offset += num_qos_levels;
    }

    /* Init flags of ports to 0s */
    s->port_flags = calloc(s->num_ports, sizeof(int));
    printf("[DEBUG] node: %ld: switch_init() done for lp %lu\n", g_tw_mynode, lp->gid);
    fflush(stdout);
}

void switch_prerun (switch_state *s, tw_lp *lp)
{   
    printf("[DEBUG] node: %ld: switch_prerun() starts for lp %lu\n", g_tw_mynode, lp->gid);
    fflush(stdout);

    tw_lpid self = lp->gid;
    kickoff_main(s, lp);
    free_traffic_config_pe_main();
    
    printf("[DEBUG] node: %ld: switch_prerun() done for lp %lu\n", g_tw_mynode, lp->gid);
    fflush(stdout);
}

void handle_arrive_event(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp)
{
    tw_lpid self = lp->gid;
    tw_stime ts;
    tw_stime ts_now = tw_now(lp);
    tw_lpid next_hop_lpid; // to be decided by the routing table
    int out_port; // to be decided by the routing table
    tw_lpid final_dest = in_msg->packet.dest;
    srTCM *meter = NULL;
#ifdef DEBUG
    if(in_msg->packet.src == PROBE_SWITCH_ID && in_msg->packet.pid == PROBE_PACKET_ID) {
        printf("ARRIVE[%lu][%d][%f]", lp->gid, s->conf->id, tw_now(lp));
        print_message(in_msg);
    }
#endif

    in_msg->packet.TTL--;
    if(in_msg->packet.TTL <= 0) {
        //discard 
        bf->c7 = 1;
        s->stats->num_packets_dropped_TTL++;
        return;
    }

    /* ------- ROUTING ------- */
    // Determine: Are you the switch that is to deliver the message or do you need to route it to another one
    int ret = 10;  // default set to be an invalid value
    const port *port = get_port_for_next_hop(s->conf, in_msg->packet.destIP, &ret); 
    if(ret == 0 && port == NULL) { //You are the final dest switch to deliver the packet
        bf->c0 = 1;  // use the bit field to record the "if" branch
        // Update statistics
        switch_update_stats(s->stats, in_msg->packet.pid, ts_now - in_msg->packet.send_time, 0);
        switch_update_flow_stats(s->stats, in_msg, lp);
        ///////////////////// STATE CHANGE
#ifdef DEBUG
        if(in_msg->packet.src == PROBE_SWITCH_ID && in_msg->packet.pid == PROBE_PACKET_ID) {
            printf("Final destination [%lu][%d][%f]", lp->gid, s->conf->id, tw_now(lp));
            print_message(in_msg);
        }
#endif
        return;
    } else if (ret == 1) {
        assert(port != NULL);
    } else if (ret < 0) {
        bf->c8 = 1;
        //printf("INFO: Packet drop -- no matching route found in lp %lu switch %d", self, s->conf->id);
        s->stats->num_packets_dropped_route++;
        return;
    } else {
        printf("ERROR: unexpected behaviour of get_port_for_next_hop()\n");
        exit(1);
    }
    // Else, you need to route it to another switch
    s->stats->received++;
    
    next_hop_lpid = switch_id_to_lp_id(port->destNode);
    out_port = port->id;


    /* ------- CLASSIFIER ------- */
    // Classify the packet into the correct meter: get the correct meter index
    int meter_index = out_port * s->num_qos_levels + in_msg->packet.type;  // TODO: use a function to wrap this calculation
    in_msg->qos_state_snapshot.meter_index = meter_index;  // save the meter index for reverse computation


    /*------- METER -------*/
    // Take a snapshot for reverse computation
    meter = &s->meter_list[meter_index];
    srTCM_state *meter_state = &in_msg->qos_state_snapshot.meter_state;
    srTCM_snapshot(meter, meter_state);

    // Update
    int color = srTCM_update(meter, in_msg, ts_now);
    ///////////////////// STATE CHANGE

    /*------- DROPPER -------*/
    // Use a dropper to decide whether to drop the packet.
    int queue_index = meter_index;
    queue_t *queue = &s->qos_queue_list[queue_index];
    int drop;

    if(color == COLOR_RED) {
        drop = 1;
    } else if(queue->size_in_bytes + in_msg->packet.size_in_bytes > queue->max_size_in_bytes) {
        drop = 1;
    } else if(color == COLOR_YELLOW) {
        bf->c5 = 1; // use the bit field to record the "if" branch
        REDdropper *dropper = &s->dropper_list[meter_index * 2];
        REDdropper_snapshot(dropper, &in_msg->qos_state_snapshot.dropper_state);  // FOR REVERSE COMPUTATION
        in_msg->qos_state_snapshot.dropper_q_time = s->dropper_list[meter_index * 2 + 1].q_time;  // Green dropper q_time, FOR REVERSE COMPUTATION
        drop = REDdropper_update(dropper, ts_now);         ///////////////////// STATE CHANGE
    } else if(color == COLOR_GREEN) {
        bf->c6 = 1; // use the bit field to record the "if" branch
        REDdropper *dropper = &s->dropper_list[meter_index * 2 + 1];
        REDdropper_snapshot(dropper, &in_msg->qos_state_snapshot.dropper_state); // FOR REVERSE COMPUTATION
        in_msg->qos_state_snapshot.dropper_q_time = s->dropper_list[meter_index * 2].q_time;  // Yellow dropper q_time, FOR REVERSE COMPUTATION
        drop = REDdropper_update(dropper, ts_now);         ///////////////////// STATE CHANGE
    } else {
        printf("ERROR: Unknown color\n");
        exit(2);
    }

    /* ------- QUEUE -------*/
    if(drop) {
        bf->c1 = 1;  // use the bit field to record the "if" branch
        switch_update_stats(s->stats, in_msg->packet.pid, 0, drop);   ///////////////////// STATE CHANGE
        return;
    } else {
        // enqueue the node and modify the routing info of the enqueued node
        ///////////////////// STATE CHANGE
        node_t *enqueued_node = queue_put(queue, in_msg);
        enqueued_node->data.next_hop = next_hop_lpid;
    }

    /* ------- DECIDE TO SEND a packet NOW OR IN THE FUTURE -------*/
    sp_scheduler *scheduler = &s->scheduler_list[out_port];
    token_bucket *shaper = &s->shaper_list[out_port];
    in_msg->port_id = out_port;  // save the out_port for reverse computation

    token_bucket_snapshot(shaper, &in_msg->qos_state_snapshot.shaper_state);
    token_bucket_consume(shaper, NULL, ts_now); // only update, therefore use NULL ///////// STATE CHANGE
    int next_pkt_size = sp_has_next(scheduler); // the size of the next packet

    // Check whether the shaper has enough token
    if (token_bucket_ready(shaper, next_pkt_size)) { // SEND OUT NOW
        bf->c2 = 1; // use the bit field to record the "if" branch

        // Use scheduler to take a packet from the queue
        node_t *node = sp_update(scheduler);  ///////// STATE CHANGE
        packet *pkt = &node->data;
        assert(pkt->size_in_bytes == next_pkt_size);
        // save the state (dequeued packet and queue index) of the scheduler for reverse computation
        sp_delta(scheduler, pkt, &in_msg->qos_state_snapshot.scheduler_state);

        // Update token of shaper
        // No need to snapshot token_bucket now, because we have already done that.
        token_bucket_consume(shaper, pkt, ts_now); ///////// STATE CHANGE

        // Calculate the delay
        double injection_delay = calc_injection_delay(pkt->size_in_bytes, s->bandwidths[out_port]);
        double propagation_delay = s->propagation_delays[out_port];
        double port_av_time = s->ports_available_time[out_port];
        ts = MAX(ts_now, port_av_time) - ts_now + injection_delay + propagation_delay;
        assert(ts >0);

        // Send the packet to the destination switch
        tw_event *e = tw_event_new(pkt->next_hop, ts, lp);
        tw_message *out_msg = tw_event_data(e);
        out_msg->packet = *pkt;
        out_msg->packet.prev_hop = self;
        out_msg->packet.next_hop = -1;
        out_msg->port_id = -1; // no use here, so set it to -1.
        out_msg->type = ARRIVE;
        tw_event_send(e);

        if(g_port_stat_flag) {
            s->port_stats[out_port].num_packets_sent++;
        }

#ifdef DEBUG
        if(out_msg->packet.src == PROBE_SWITCH_ID && out_msg->packet.pid == PROBE_PACKET_ID) {
            printf("schedule new ARRIVE event: from_lpid %lu, next_hop_lpid %lu\n", self, pkt->next_hop);
        }
#endif

        free(node);

        // If the queue is empty, then update droppers' q_time
        if(scheduler->queue_list[scheduler->last_priority].num_packets == 0) {
            int dropper_index = scheduler->last_priority + out_port * s->num_qos_levels * 2;
            REDdropper *dropper;
            dropper = &s->dropper_list[dropper_index];  // yellow dropper
            REDdropper_time_update(dropper, ts_now);  /////// STATE CHANGE, but we have taken snapshot before
            dropper = &s->dropper_list[dropper_index + 1];  // green dropper
            REDdropper_time_update(dropper, ts_now);  /////// STATE CHANGE, but we have taken snapshot before
        }

        s->stats->num_packets_sent++;
        // For reverse computation
        in_msg->qos_state_snapshot.port_available_time_rc = port_av_time;
        // Update port available time
        s->ports_available_time[out_port] = MAX(ts_now, port_av_time) + injection_delay;  /////// STATE CHANGE
#ifdef DEBUG
        if(out_msg->packet.src == PROBE_SWITCH_ID && out_msg->packet.pid == PROBE_PACKET_ID) {
            printf("Send out now [%lu][%d][%f] ", lp->gid, s->conf->id, tw_now(lp));
            print_message(out_msg);
        }
#endif
    } else { // SEND OUT LATER
        // If the sending handler is [NOT] already issuing recursive sending events, then schedule a new SEND event here
        if(!s->port_flags[out_port]) {
            // Send out in the future! Schedule a future SEND event to myself
            bf->c3 = 1; // use the bit field to record the "if" branch
            s->port_flags[out_port] = 1;  // Set the flag for this port, indicating the port can self-trigger SEND events
            /////// STATE CHANGE

            ts = token_bucket_next_available_time(shaper, next_pkt_size) - ts_now;
            if(ts == 0) { // Fix calculation precision problem
                ts += MIN_TIME_PRECISION;
            }
            assert(ts >0);

            tw_event *e = tw_event_new(self,ts,lp);
            tw_message *out_msg = tw_event_data(e);
            out_msg->type = SEND;
            out_msg->port_id = out_port;
            tw_event_send(e);

#ifdef DEBUG
            if(out_msg->packet.src == PROBE_SWITCH_ID && out_msg->packet.pid == PROBE_PACKET_ID) {
                printf("-----Schedule to SEND at: now+%f. queue size: %d, %d, %d.\n", ts,
                   scheduler->queue_list[0].num_packets, scheduler->queue_list[1].num_packets,
                   scheduler->queue_list[2].num_packets);
        }
#endif
        }
    }

}

void handle_arrive_event_rc(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp) {

    in_msg->packet.TTL++;
    
    // TTL reaches 0
    if (bf->c7) {
        s->stats->num_packets_dropped_TTL--;
        return;
    }
    // Final hop
    if (bf->c0) {
        switch_update_stats_reverse(s->stats, 0);
        switch_update_flow_stats_RC(s->stats, in_msg, lp);
        return;
    }
    if (bf->c8) {
        s->stats->num_packets_dropped_route--;
        return;
    }
    s->stats->received--;

    /* ------- METER ------- */
    int meter_index = in_msg->qos_state_snapshot.meter_index;
    srTCM_update_reverse(&s->meter_list[meter_index], &in_msg->qos_state_snapshot.meter_state);

    /* ------- DROPPER --------*/
    if (bf->c5) {
        REDdropper_update_reverse(&s->dropper_list[meter_index * 2], &in_msg->qos_state_snapshot.dropper_state);
        s->dropper_list[meter_index * 2 + 1].q_time = in_msg->qos_state_snapshot.dropper_q_time;
    } else if (bf->c6) {
        REDdropper_update_reverse(&s->dropper_list[meter_index * 2 + 1], &in_msg->qos_state_snapshot.dropper_state);
        s->dropper_list[meter_index * 2].q_time = in_msg->qos_state_snapshot.dropper_q_time;
    }

    // Packet dropped
    if (bf->c1) {
        switch_update_stats_reverse(s->stats, 1);
        return;
    }

    // If the program runs to this place, it means the packet is enqueued.


    /* SCHEDULER */
    /* This must be put prior than the reverse computation of QUEUE.
     * Because in the forward computation, the queue sometimes is modified twice: we first enqueue, then dequeue.
     * Here in the reverse computation, we need to reverse the dequeue first, then reverse the enqueue.
     * */
    if (bf->c2) { // Sent out now
        sp_scheduler *scheduler = &s->scheduler_list[in_msg->port_id];
        sp_update_reverse(scheduler, &in_msg->qos_state_snapshot.scheduler_state);
        // No need to reverse shaper's tokens now, but reverse in later lines.
        s->ports_available_time[in_msg->port_id] = in_msg->qos_state_snapshot.port_available_time_rc;
        s->stats->num_packets_sent--;
        
        if(g_port_stat_flag) {
            s->port_stats[in_msg->port_id].num_packets_sent--;
        }

    }

    if (bf->c3) { // Sent out in the future
        s->port_flags[in_msg->port_id] = 0;
    }

    /* ------- SHAPER ------- */
    token_bucket *shaper = &s->shaper_list[in_msg->port_id];
    token_bucket_consume_reverse(shaper, &in_msg->qos_state_snapshot.shaper_state);


    /* ------- QUEUE ------- */
    int queue_index = meter_index;
    queue_t *queue = &s->qos_queue_list[queue_index];
    queue_put_reverse(queue);

}


void handle_send_event(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp)
{
    /* Should only use in_msg->port_id. Do not use other fields of in_msg */
    tw_lpid self = lp->gid;
    tw_lpid next_hop;
    tw_stime ts;
    tw_stime ts_now = tw_now(lp);
    int out_port = in_msg->port_id;
    sp_scheduler *scheduler = &s->scheduler_list[out_port];
    token_bucket *shaper = &s->shaper_list[out_port];
#ifdef DEBUG

    if(in_msg->packet.src == PROBE_SWITCH_ID && in_msg->packet.pid == PROBE_PACKET_ID) {
        printf("SEND[%lu][%f]\n", self, tw_now(lp));
        printf("-----Handle Send. queue size: %d, %d, %d.\n", scheduler->queue_list[0].num_packets,
               scheduler->queue_list[1].num_packets, scheduler->queue_list[2].num_packets);
    }
#endif

    /* ------- DECIDE TO SEND a packet NOW OR IN THE FUTURE -------*/
    in_msg->port_id = out_port;  // save the out_port for reverse computation

    token_bucket_snapshot(shaper, &in_msg->qos_state_snapshot.shaper_state);
    token_bucket_consume(shaper, NULL, ts_now); ///////// STATE CHANGE
    int next_pkt_size = sp_has_next(scheduler); // the size of the next packet
    assert(next_pkt_size);

    // Check whether the shaper has enough token
    if (token_bucket_ready(shaper, next_pkt_size)) { // SEND OUT NOW
        bf->c0 = 1; // use the bit field to record the "if" branch

        // Use scheduler to dequeue a packet. Need to free the memory later within this function.
        node_t *node = sp_update(scheduler);  /////// STATE CHANGE
        packet *pkt = &node->data;
        assert(pkt->size_in_bytes == next_pkt_size);
        next_hop = pkt->next_hop;
        // save the state (dequeued packet and queue index) of the scheduler for reverse computation
        sp_delta(scheduler, pkt, &in_msg->qos_state_snapshot.scheduler_state);

        // Update token of shaper
        // No need to snapshot token_bucket now, because we have already done that.
        token_bucket_consume(shaper, pkt, ts_now);  /////// STATE CHANGE

        // Calculate the delay
        double injection_delay = calc_injection_delay(pkt->size_in_bytes, s->bandwidths[out_port]);
        double propagation_delay = s->propagation_delays[out_port];
        double port_av_time = s->ports_available_time[out_port];
        ts = MAX(ts_now, port_av_time) - ts_now + injection_delay + propagation_delay;
        assert(ts >0);

        // Then send the packet to the destination
        tw_event *e = tw_event_new(next_hop, ts, lp);
        tw_message *out_msg = tw_event_data(e);
        out_msg->packet = *pkt;  // TODO: check if this is correct
        out_msg->packet.prev_hop = self;
        out_msg->packet.next_hop = -1;
        out_msg->port_id = -1; // no use here, so set it to -1.
        out_msg->type = ARRIVE;
        tw_event_send(e);

        if(g_port_stat_flag) {
            s->port_stats[out_port].num_packets_sent++;
        }

        free(node);

        // If the queue is empty, then update droppers' q_time
        if(scheduler->queue_list[scheduler->last_priority].num_packets == 0) {
            bf->c2 = 1;
            int dropper_index = scheduler->last_priority + out_port * s->num_qos_levels * 2;
            REDdropper *dropper;
            dropper = &s->dropper_list[dropper_index];  // yellow dropper
            in_msg->qos_state_snapshot.dropper_q_time = dropper->q_time;  // FOR REVERSE COMPUTATION
            REDdropper_time_update(dropper, ts_now);  /////// STATE CHANGE
            dropper = &s->dropper_list[dropper_index + 1];  // green dropper
            REDdropper_time_update(dropper, ts_now);  /////// STATE CHANGE
        }

        s->stats->num_packets_sent++;
        // For reverse computation
        in_msg->qos_state_snapshot.port_available_time_rc = port_av_time;
        // Update port available time
        s->ports_available_time[out_port] = MAX(ts_now, port_av_time) + injection_delay;  /////// STATE CHANGE
        // Update statistics
#ifdef DEBUG
        if(out_msg->packet.src == PROBE_SWITCH_ID && out_msg->packet.pid == PROBE_PACKET_ID) {
            printf("-----Send now. ");
            print_message(out_msg);
    }
#endif

        // If the scheduler has more to send, then schedule a new SEND event
        if(sp_has_next(scheduler)) { // HAS MORE TO SEND
            next_pkt_size = sp_has_next(scheduler);
        } else {
            bf->c1 = 1; // use the bit field to record the "if" branch
            s->port_flags[out_port] = 0;  // Clear the flag for this port, indicating the port will not self-trigger SEND events
            /////// STATE CHANGE
            return; // return now!
        }
    }

    // SEND OUT LATER
    ts = token_bucket_next_available_time(shaper, next_pkt_size) - ts_now;
    if(ts == 0) { // Fix calculation precision problem
        ts += MIN_TIME_PRECISION;
    }
    assert(ts >0);

    tw_event *e = tw_event_new(self,ts,lp);
    tw_message *out_msg = tw_event_data(e);
    out_msg->type = SEND;
    out_msg->port_id = out_port;
    tw_event_send(e);
#ifdef DEBUG
        if(out_msg->packet.src == PROBE_SWITCH_ID && out_msg->packet.pid == PROBE_PACKET_ID) {
            printf("-----Schedule to SEND at: now+%f. queue size: %d, %d, %d.\n", ts,
                   scheduler->queue_list[0].num_packets, scheduler->queue_list[1].num_packets,
                   scheduler->queue_list[2].num_packets);
        }
#endif

}

void handle_send_event_rc(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp) {
    int out_port = in_msg->port_id;

    token_bucket *shaper = &s->shaper_list[out_port];
    token_bucket_consume_reverse(shaper, &in_msg->qos_state_snapshot.shaper_state);

    if(bf->c0) {
        sp_scheduler *scheduler = &s->scheduler_list[out_port];
        if(bf->c2) { // must before the reverse of the scheduler
            int dropper_index = scheduler->last_priority + out_port * s->num_qos_levels * 2;
            s->dropper_list[dropper_index].q_time = in_msg->qos_state_snapshot.dropper_q_time;  // yellow dropper
            s->dropper_list[dropper_index + 1].q_time = in_msg->qos_state_snapshot.dropper_q_time;  // green dropper
        }
        sp_update_reverse(scheduler, &in_msg->qos_state_snapshot.scheduler_state);
        s->ports_available_time[out_port] = in_msg->qos_state_snapshot.port_available_time_rc;
        s->stats->num_packets_sent--;
        
        if(g_port_stat_flag) {
            s->port_stats[out_port].num_packets_sent--;
        }

    }
    if(bf->c1) {
        s->port_flags[out_port] = 1;
    }


}




void switch_event_handler(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp)
{

    *(int *) bf = (int) 0;  // initialise the bit field. https://github.com/ROSS-org/ROSS/wiki/Tips-&-Tricks
    s->stats->events++;
    switch (in_msg->type) {
        case ARRIVE :
        {
            handle_arrive_event(s,bf,in_msg,lp);
            break;
        }
        case SEND :
        {
            handle_send_event(s,bf,in_msg,lp);
            break;
        }
        case KICKOFF:
        {
            handle_kickoff_event_main(s,bf,in_msg,lp);
            break;
        }
        default :
        {
            printf("ERROR: Invalid message type\n");
            return;
        }

    }

}



void switch_RC_event_handler(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp)
{
    //printf("REVERSE[%llu][%f]msg_type: %d\n", lp->gid, tw_now(lp), in_msg->type);
    s->stats->events--;
    switch (in_msg->type) {
        case ARRIVE :
        {
            handle_arrive_event_rc(s, bf, in_msg, lp);
            break;
        }
        case SEND :
        {
            handle_send_event_rc(s, bf, in_msg, lp);
            break;
        }
        case KICKOFF:
        {
            handle_kickoff_event_main_rc(s,bf,in_msg,lp);
            break;
        }
        default :
        {
            printf("ERROR: Invalid message type\n");
            return;
        }
    }

}

void switch_final(switch_state *s, tw_lp *lp)
{
     tw_lpid self = lp->gid;
    print_switch_stats(s, lp);
#ifdef TRACE
    write_switch_stats_to_file(s, lp);
#endif
    switch_free_stats(s);

}

void event_trace(tw_message *m, tw_lp *lp, char *buffer, int *collect_flag)
{
    (void) m;
    (void) lp;
    (void) buffer;
    (void) collect_flag;
    return;
}


void sample_event_collect(switch_state *s, tw_bf *b, tw_lp *analysis_lp, model_sample *sample_buffer)
{   
    int key;
    flow_stat *flow;
    // Assign the data_array pointer to the correct location in the allocated memory
    sample_buffer->data_array = (flow_stat *)(sample_buffer + 1);
    sample_buffer->num_flows = s->stats->num_flows;

    if (s->stats->num_flows > g_max_num_sampled_flows) {
        tw_error(TW_LOC, "Too many flows (%d) to be sampled in the switch %ld. Please increase --max-sample-flows to be larger than this value.\n", 
            s->stats->num_flows, 
            s->conf->id
            );
    }

    for(int i = 0; i < s->stats->num_flows; i++) {
        key = s->stats->flow_keys[i];
        if(key < 0) {
            for(int j = 0; j < s->stats->num_flows; j++) {
                printf("flow key: %d\n",  s->stats->flow_keys[j]);
            }
            tw_error(TW_LOC, "The flow key is invalid: %d\n", key);
        }
        flow = s->stats->flows[key];
        if(flow == NULL) {
            tw_error(TW_LOC, "The flow is NULL\n");
        }
        sample_buffer->data_array[i] = *flow;  // copy to buffer

        //  TEST
        if (flow->count <= 0) {
            for(int j = 0; j <= i; j++) {
                printf("item id: %d flow_key(lpid): %d, src_switch_id: %ld \n", j, s->stats->flow_keys[j], lp_id_to_switch_id(key));
                print_flow_stat(s->stats->flows[s->stats->flow_keys[j]]);
            }
            tw_error(TW_LOC, "The flow count is not positive: %d\n", flow->count);
        }

        // STATE CHANGE: reset the flow stats
        flow->count = 0;
        flow->avg_delay = 0;
        flow->jitter = 0;
        flow->completed_avg_hops = 0;
        flow->src_switch_id = -1;  // Not necessary
        s->stats->flow_keys[i] = -1;  // reset the key
    }
    // STATE CHANGE: Reset the number of flows
    s->stats->num_flows = 0;

    // Assign switch statistics
    sample_buffer->drop_count = s->stats->num_packets_dropped + s->stats->num_packets_dropped_route + s->stats->num_packets_dropped_TTL; 
    sample_buffer->rcvd_final_dst_count = s->stats->num_packets_recvd;
    sample_buffer->forward_count = s->stats->num_packets_sent;
    sample_buffer->rcvd_count = s->stats->received; 
    sample_buffer->gen_count = s->stats->num_packets_gen;  

}

void sample_event_collect_RC(switch_state *s, tw_bf *b, tw_lp *analysis_lp, model_sample *sample_buffer)
{   
    // printf("\n1 ");
    int key;
    if(s->stats->num_flows > 0) {
        for(int i = 0; i < s->stats->num_flows; i++) {
            printf("flow_key: %d\n", s->stats->flow_keys[i]);
            print_flow_stat(s->stats->flows[s->stats->flow_keys[i]]);
        }
        tw_error(TW_LOC, "The number of flows should be 0, but it is %d\n", s->stats->num_flows);
    }
    for(int i = 0; i < sample_buffer->num_flows; i++) {
        if(sample_buffer->data_array[i].count == 0) {
            tw_error(TW_LOC, "The flow count is 0\n");
        }
        // printf("2 sample_buffer[i].count: %d ", sample_buffer[i].count);
        // printf("sample_buffer[i].src_switch_id: %d\n", sample_buffer[i].src_switch_id);
        key = switch_id_to_lp_id(sample_buffer->data_array[i].src_switch_id);
        // printf("3 sample_buffer[i].src_switch_id: %d, key: %d ", sample_buffer[i].src_switch_id, key);
        // printf("s->stats->flows[key] %p ", s->stats->flows[key]);
        memcpy(s->stats->flows[key], &sample_buffer->data_array[i], sizeof(flow_stat));  // copy back to the stats
        // printf("4 ");
        s->stats->flow_keys[i] = key;  // restore the key
        if(key < 0) {
            tw_error(TW_LOC, "The flow key is invalid: %d src_switch_id: %d\n", key, sample_buffer->data_array[i].src_switch_id);
        }
        // printf("5 ");
        s->stats->num_flows++;
        // printf("6 - ");
    }
    assert(s->stats->num_flows == sample_buffer->num_flows);
    // printf("---- \n");
}

