// What a plugin that runs apart asks of openkal beyond what every image asks. An image imports these names weakly
// (openkal SPEC 12.2), so that a plugin or a host that opens nothing apart loads where they are not provided, and asks
// whether one was bound before it is called. A program of a system has them in its link.
#if defined(OPENKAL_PLUGIN_IMAGE)
#pragma weak kal_conn_limits
#pragma weak kal_conn_pair
#pragma weak kal_conn_recv
#pragma weak kal_conn_send
#pragma weak kal_fs_dir_attenuate
#pragma weak kal_fs_list_begin
#pragma weak kal_fs_list_next
#pragma weak kal_fs_open
#pragma weak kal_fs_open_dir
#pragma weak kal_fs_preopen
#pragma weak kal_fs_preopen_count
#pragma weak kal_fs_props
#pragma weak kal_fs_read_at
#pragma weak kal_fs_resolved_name
#pragma weak kal_fs_truncate
#pragma weak kal_map_file
#pragma weak kal_map_release
#pragma weak kal_process_job_limit
#pragma weak kal_process_job_terminate
#pragma weak kal_process_spawn
#pragma weak kal_process_terminate
#pragma weak kal_process_wait
#pragma weak kal_timeout_wait_process
#define OPENKAL_PLUGIN_BOUND(name) (&name != nullptr)
#else
#define OPENKAL_PLUGIN_BOUND(name) true
#endif
