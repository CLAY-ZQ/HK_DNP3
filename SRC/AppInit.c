/*
 * @Author: clay
 * @Date: 2024-07-17 09:18:35
 * @LastEditors: clay
 * @LastEditTime: 2025-02-24 15:55:09
 * @FilePath: \ProjectSource\rtpd.hmi\hmi2.1\dnp30\SRC\AppInit.c
 * @Description: 
 * 
 * Copyright (c) 2024 by ${git_name_email}, All Rights Reserved. 
 */

/***************************AppInit.c*******************************
*                                                                  *
*    This file is to provide interface to initilize the application*
*Compoents, and init some system variable which needed to be set by*
*Application                                                       *
*                                                                  *
********************************************************************/

#include "uapcslave.h"
#include "Dnp30.h"
#include "version.h"

#include <stdlib.h>
#include <stdio.h>

DNP30 *pDnp30;

#if (USER_ZLOG == 1)
zlog_category_t *c;
#endif


int appNewComponent()
{
    //this board, the first htm create interrupt signal      
    //at least and at most ,one master
    setHtmInterruptMode(1,1);
    
#ifdef R213_Q16BITS
    DNP_DEBUG("DNP30 Q16Bits version %s at %s %s\n",version_info.version,version_info.date,version_info.time);
#else
    DNP_DEBUG("DNP30 version %s at %s %s\n",version_info.version,version_info.date,version_info.time);
#endif


#if (USER_ZLOG == 1)
    int rc;
    if((rc = zlog_init("/home/zlog.conf")))
    {
        printf("zlog init fail \n");
    }
    else
    {
        printf("zlog init success \n");
    }

    c = zlog_get_category("my_cat");
    if(!c)
    {
        printf("get category fail \n");
        zlog_fini();
    }
    else
    {
        printf("get category success \n");
    }
#endif


    pDnp30 = newDnp30(NULL,comp_config->item[0].instance);
    if(pDnp30 == NULL)
    {
        DNP_DEBUG("newDnp30 failed!\n");
        return -1;
    }
    else
        DNP_DEBUG("newDnp30 success!\n");
    
    defineSignalOut((Component *)pDnp30,(void *)&version,"version type=l level=4");
	defineSignalOut((Component *)pDnp30,(void *)&lib_version,"lib_version type=l level=4");
    return 0;
}


int appInitComponent()
{
    /*Init component*/
    DNP_DEBUG("initDnp30 start\n");

    if(initDnp30(pDnp30) < 0)
    {
        DNP_DEBUG("initDnp30 failed!\n");
        return -1;
    }
    else
        DNP_DEBUG("initDnp30 success\n");
    
    return 0;
}

