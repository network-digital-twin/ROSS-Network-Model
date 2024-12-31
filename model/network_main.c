#include <assert.h>
#include "network.h"
#include <time.h>
#include <sys/stat.h>
//#define DEBUG

// Define LP types for Terminal and Switch
tw_lptype model_lps[] =
{

        {
            (init_f) NULL,
            (pre_run_f) NULL,
            (event_f) NULL,
            (revent_f) NULL,
            (commit_f) NULL,
            (final_f) NULL,
            (map_f) NULL,
            0
        },
        {
            (init_f) switch_init,
            (pre_run_f) switch_prerun,
            (event_f) switch_event_handler,
            (revent_f) switch_RC_event_handler,
            (commit_f) NULL,
            (final_f) switch_final,
            (map_f) custom_mapping_lp_to_pe,
            sizeof(switch_state)
            },
        { 0 },
};


st_model_types model_types[] = {
    {NULL,
     0,	
    NULL, 
    0 ,	
    NULL, 
    NULL,
    0},
    {(ev_trace_f) event_trace,  			/* function pointer to collect data about events for given LP */
     0,										/* size of data collected from model for each event */
    NULL, // (model_stat_f) stats_collect, 	/* function pointer to collect model-level data  (GVT-based and real-time sampling mode) */
    0 , // sizeof(int),							/* size of data collected from model at sampling points */
    (sample_event_f) sample_event_collect,				/* function pointer for virtual time sampling of model data */
    (sample_revent_f) sample_event_collect_RC,				/* RC function pointer for virtual time sampling of model data */
    sizeof(model_sample) + sizeof(flow_stat) * 10},			/* size of data collected using virtual time sampling, this will be automatically set by each lP */ 
    {0}
};

//Define command line arguments default values

tw_lpid total_terminals= 0;
tw_lpid total_switches = 5097;

char home_path[1024] = "/home/nan42/codes-dev/ROSS-Network-Model";
char partition_path[1024] = "/home/nan42/codes-dev/ROSS-Network-Model/partition/star256/star256.txt.part.1";
char trace_file[1024] = "";
char route_path[1024] = "/home/nan42/codes-dev/ROSS-Network-Model/data/zte_parsed_data_06242024/switches_data";
char switch_to_lp_file[512] = "/home/nan42/codes-dev/ROSS-Network-Model/data/zte_parsed_data_06242024/lp_to_switch_mapping.txt";
char stat_out_path[1024] = "";
char stat_out_file[1024] = "stats.csv";

char *trace_path = trace_file;
char *route_dir_path = route_path;
char *home_dir = home_path;
char *partition_file = partition_path;
char *out_dir = NULL;
char *stat_out_dir = stat_out_path;
char *stat_out_file_name = stat_out_file;

int queue_capacity_0 = 5000000; // 5MB: ~3571 packets
int queue_capacity_1 = 20000000; // 20MB: ~14285 packets
int queue_capacity_2 = 20000000; // 20MB: ~14285 packets

uint32_t srTCM_CBS = 1400*50*8;
uint32_t srTCM_EBS = 1400*500*8;

tw_stime propagation_delay = 4000; // 4000ns = 4us
double traffic_gen_load = 0.1; // 10% load of traffic for each output port bandwidth

char g_port_stat_flag = 0;
char g_event_stat_flag = 0;
char g_switch_stat_flag = 0;

unsigned int g_max_num_sampled_flows = 10;

//Command line opts
const tw_optdef model_opts[] = {
        TWOPT_GROUP("Network Model"),
        TWOPT_UINT("switches", total_switches, "Number of switches in simulation"),
        TWOPT_CHAR("trace-path", trace_file, "Path to the trace file"),
        TWOPT_CHAR("model-home", home_path, "Path to the home directory of the model, used for determine output paths"),
        TWOPT_CHAR("partition-path", partition_path, "Path to the partition file"),
        TWOPT_CHAR("route-path", route_path, "Path to the routing directory"),
        TWOPT_CHAR("switch-to-lp-file", switch_to_lp_file, "Path to the switch to LP mapping file"),
        TWOPT_CHAR("stat-output-path", stat_out_path, "Path to the output directory for statistics"),
        TWOPT_CHAR("stat-output-file", stat_out_file, "File name for statistics output"),
        TWOPT_DOUBLE("propagation-delay", propagation_delay, "Propagation delay in ns"),
        TWOPT_UINT("queue-capacity-0", queue_capacity_0, "Queue capacity (bytes) for priority 0"),
        TWOPT_UINT("queue-capacity-1", queue_capacity_1, "Queue capacity (bytes) for priority 1"),
        TWOPT_UINT("queue-capacity-2", queue_capacity_2, "Queue capacity (bytes) for priority 2"),
        TWOPT_DOUBLE("traffic-gen-load", traffic_gen_load, "Traffic generation load"),
        TWOPT_UINT("max-sample-flows", g_max_num_sampled_flows, "Maximum number of sampled flows"),
        TWOPT_UINT("srtcm-cbs", srTCM_CBS, "srTCM CBS"),
        TWOPT_UINT("srtcm-ebs", srTCM_EBS, "srTCM EBS"),
        TWOPT_CHAR("port-stat", g_port_stat_flag, "Collect port statistics"),
        TWOPT_CHAR("event-stat", g_event_stat_flag, "Collect event statistics"),
        TWOPT_CHAR("switch-stat", g_switch_stat_flag, "Collect switch statistics"),
    TWOPT_END()
};


//Displays simple settings of the simulation
void displayModelSettings()
{
    if(g_tw_mynode ==0)
    {
        for (int i = 0; i < 30; i++)
        {
            printf("*");
        }
        printf("\n");
        printf("Network Model Configuration:\n");
        printf("\t nnodes: %i\n", tw_nnodes());
        // printf("\t g_tw_nlp: %lu\n", g_tw_nlp);
        printf("\t custom_LPs_per_pe: %i\n\n", num_LPs_per_pe);
        printf("\t total_terminals: %lu\n", total_terminals);
        printf("\t total_switches: %lu\n\n", total_switches);

        for (int i = 0; i < 30; i++)
        {
            printf("*");
        }
        printf("\n");

    }
}

// 0 for success, -1 for failure
int create_out_dir() {
    // get current time
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    char str_time[25];
    sprintf(str_time, "%d-%02d-%02d_%02d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);

    char str[100];
    // create the directories
    strcpy(str, home_dir);
    strcat(str, "/");
    strcat(str, "output");
    if(g_tw_mynode == 0){
        mkdir(str, 0777);
    }

    strcat(str, "/");
    strcat(str, str_time);
    puts(str);

    out_dir = (char *)malloc(strlen(str) + 1);
    strcpy(out_dir, str);

    int result = 0;
    if(g_tw_mynode == 0) {
        result = mkdir(str, 0777);
        strcat(str, "/");
        strcat(str, "raw");
        result += mkdir(str, 0777);
    }
    return result;
}

//for doxygen
#define network_main main
int network_main(int argc, char** argv, char **env)
{
    tw_lp *lp;
    // Re-set parameters here
    g_tw_ts_end = 1000.0*1000.0*1000.0;  // simulation end time

    tw_opt_add(model_opts);
    tw_init(&argc, &argv);

    if(tw_nnodes() > 1) {
	    printf("%s\n",partition_file);
    }
#ifdef DEBUG
    // debug mode, need to attach a debugger after run
    // See: https://www.jetbrains.com/help/clion/openmpi.html#debug-procedure
    if(tw_nnodes() > 1)
    {
        int i = 0;
        while (!i)
            sleep(5);
    }
#endif
    if(g_tw_mynode==tw_nnodes()-1) {
        g_tw_events_per_pe = 1500000;
    } else {
        g_tw_events_per_pe = 1000000;
    }
    printf("%u\n",g_tw_events_per_pe);
    

    //Useful ROSS variables and functions
    // tw_nnodes() : number of nodes/processors defined
    // g_tw_mynode : my node/processor id (mpi rank)

    tw_lpid total_lps = total_terminals + total_switches;

    if(tw_nnodes() > 1) {
        //Custom Mapping
        g_tw_mapping = CUSTOM;
        g_tw_custom_initial_mapping = &custom_mapping_setup;
        g_tw_custom_lp_global_to_local_map = &custom_mapping_lpgid_to_local;
        
        // figure out how many LPs are on this PE
        init_partition(partition_file, total_lps);
        num_LPs_per_pe = pe_to_num_lps[g_tw_mynode];
    } else {
        num_LPs_per_pe = total_lps;
        lp_to_pe = (tw_lpid *)calloc(total_lps, sizeof(tw_lpid));
    }

    //Useful ROSS variables (set from command line)
    // g_tw_events_per_pe
    // g_tw_lookahead
    // g_tw_nlp
    // g_tw_nkp
    // g_tw_synchronization_protocol

    init_switch_to_lp(switch_to_lp_file);

    g_tw_lookahead = 1;

    assert(traffic_gen_load >= 0 && traffic_gen_load <= 1);

    //set up LPs within ROSS
    tw_define_lps(num_LPs_per_pe, sizeof(tw_message));
    // note that g_tw_nlp gets set here by tw_define_lps

    // IF there are multiple LP types
    //    you should define the mapping of GID -> lptype index
    g_tw_lp_typemap = lpTypeMapper;

    // Set up the instrumentation (must before the call to tw_lp_setup_types())
	g_st_model_types = model_types;

    // set the global variable and initialize each LP's type
    g_tw_lp_types = model_lps;
    tw_lp_setup_types();

    if(g_tw_mynode ==0) {
        printf("simulation end time: %f\n", g_tw_ts_end);
    }
    displayModelSettings();

#ifdef TRACE
    // prepare output directory
    int result = create_out_dir();
    assert(result == 0);
#endif

    if(g_port_stat_flag) {
         // global file pointer
        mkdir("tmp", 0777);
        char *dpath = "tmp";
        char debugfilename[100];
        sprintf(debugfilename, "%s/node_%ld_output_file.txt", dpath, g_tw_mynode);
        node_out_file = fopen(debugfilename,"w");
    }
////////////////////////////////////////////////////
    tw_run();
////////////////////////////////////////////////////

    // ---- Dump the stats of each LP ----
    if(g_event_stat_flag) {
        char dir_path[256];
        sprintf(dir_path, "%s/%s", stat_out_dir, "tmp2");
        if (g_tw_mynode == 0) {
            // Create a temporary directory to store the outputs
            mkdir(dir_path, 0777);
            printf("---------------\n");
            printf("stats output path: %s\n", dir_path);
        } 
        MPI_Barrier(MPI_COMM_WORLD); // wait for all processes to finish their tasks

        // 打开本地 CSV 文件
        char filename[512];
        sprintf(filename, "%s/lp_stats_output_%ld.csv", dir_path, g_tw_mynode);
        FILE *file = fopen(filename, "a");
        if (file == NULL) {
            perror("Failed to open file");
        }

        // Iterate over all LPs on this PE (MPI process)
        for (int i = 0; i < g_tw_nlp; i++) {
            lp = tw_getlp(i);
            st_lp_stats *stats = lp->lp_stats;
            // 写入结构体内容
            fprintf(file, "%lu,%u,%lu,%u,%u,%u,%u,%u,%.2f\n", 
                    g_tw_mynode, ((switch_state *) lp->cur_state)->conf->id, lp->gid,
                    stats->s_nevent_processed, stats->s_nevent_abort, stats->s_e_rbs,
                    stats->s_nsend_network, stats->s_nread_network, stats->efficiency);
            
        }
        fclose(file);

        MPI_Barrier(MPI_COMM_WORLD);  // wait for all processes to finish their tasks

        if(g_tw_mynode == 0) {
            char merged_filename[256];
            sprintf(merged_filename, "%s/%s", stat_out_dir, stat_out_file_name);
            // Merge all the files and delete individual files
            char header[512] = "PEID,SWITCH_ID,LPID,S_NEVENT_PROCESSED,S_NEVENT_ABORT,S_E_RBS,S_NSEND_NETWORK,S_NREAD_NETWORK,EFFICIENCY";
            merge_files(dir_path, merged_filename, header);
        }
    }

    // ---- Dump the stats of each switch ----
    if(g_switch_stat_flag) {
        char dir_path[256];
        sprintf(dir_path, "%s/%s", stat_out_dir, "tmp3");
        if (g_tw_mynode == 0) {
            // Create a temporary directory to store the outputs
            mkdir(dir_path, 0777);
            printf("---------------\n");
            printf("stats output path: %s\n", dir_path);
        } 
        MPI_Barrier(MPI_COMM_WORLD); // wait for all processes to finish their tasks

        // 打开本地 CSV 文件
        char filename[512];
        sprintf(filename, "%s/switch_stats_output_%ld.csv", dir_path, g_tw_mynode);  //////////////////////////
        FILE *file = fopen(filename, "a");
        if (file == NULL) {
            perror("Failed to open file");
        }

        // Iterate over all LPs on this PE (MPI process)
        for (int i = 0; i < g_tw_nlp; i++) {
            lp = tw_getlp(i);
            stats *s_stats = ((switch_state *) lp->cur_state)->stats;   /////////
            // 写入结构体内容 
            /////////////////////////////////
            switch_state *s = lp->cur_state;
            fprintf(file, "%lu,%u,%lu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n", 
                    g_tw_mynode, s->conf->id, lp->gid,
                    s_stats->num_packets_gen,
                    s_stats->num_packets_recvd + s_stats->received + s_stats->num_packets_dropped + s_stats->num_packets_dropped_route + s_stats->num_packets_dropped_TTL,
                    s_stats->num_packets_recvd, // final destination && not dropped
                    s_stats->received,  // not final destination && not dropped
                    s_stats->num_packets_dropped_route,
                    s_stats->num_packets_dropped_TTL,
                    s_stats->num_packets_dropped, // dropped not due to routing nor TTL
                    s_stats->num_packets_sent
                    );
            
        }
        fclose(file);

        MPI_Barrier(MPI_COMM_WORLD);  // wait for all processes to finish their tasks

        if(g_tw_mynode == 0) {
            char merged_filename[256];
            sprintf(merged_filename, "%s/%s", stat_out_dir, "switch-stats.csv");
            // Merge all the files and delete individual files
            char header[512] = "PEID,SWITCH_ID,LPID,GEN,IN_TOTAL,IN_FINAL,IN_FORWARD,DROP_ROUTE,DROP_TTL,DROP_OTHER,OUT";
            merge_files(dir_path, merged_filename, header);
        }
    }

////////////////////////////////////////////////////
    tw_end();
////////////////////////////////////////////////////

  
    if(g_port_stat_flag) {
        fclose(node_out_file);
        if(g_tw_mynode == 0) {
            const char *dir_path = "tmp";             // Directory where files are stored
            const char *merged_filename = "nodes_output.txt";  // Name of the final merged file

            // Merge all the files and delete individual files
            merge_files(dir_path, merged_filename, NULL);
        }
    }

    return 0;
}
