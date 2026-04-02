// //#ifdef STANDALONE

// #include "stdio.h"
// #include "REMOTE_API.h"

// void remoteCallback(REMOTE_EN_SWITCH type, unsigned int val)
// {
//     printf("cb set %d - %d\n", type, val);
// }

// #if 1
// int main()
// {
//     printf("[DEBUG] Registering remote callback...\n");
//     REMOTE_RegisterCallback(remoteCallback);
    
//     printf("[DEBUG] Starting REMOTE server on port 8888 with 4 threads...\n");
//     REMOTE_Start(8888, 4);
//     printf("[DEBUG] REMOTE server started successfully\n");

//     printf("[INFO] Press any key to stop...\n");
//     getchar();

//     printf("[DEBUG] Stopping REMOTE server...\n");
//     REMOTE_Stop();
//     printf("[DEBUG] REMOTE server stopped\n");

//     return 0;
// }
//     #endif

// // #endif