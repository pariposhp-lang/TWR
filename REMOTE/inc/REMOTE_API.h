#ifndef RC_API_H
#define RC_API_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum 
{
    //eREMOTE_RANGE  = 0,
    //eREMOTE_MODE  = 1,
	eREMOTE_VIEW  = 0,
    eREMOTE_VIDEO  = 1

} REMOTE_EN_SWITCH;

typedef void (*REMOTE_SwitchCallback)(REMOTE_EN_SWITCH, unsigned int);

void REMOTE_Start(unsigned short port, int coreId);

void REMOTE_Stop();

void REMOTE_RegisterCallback(REMOTE_SwitchCallback cb);

#ifdef __cplusplus
}
#endif

#endif 