/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    app_netxduo.c
  * @author  MCD Application Team
  * @brief   NetXDuo applicative file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2020-2021 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "app_netxduo.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "nxd_ftp_server.h"
#include "nx_web_http_server.h"
#include "main.h"
#include "udp_link.h"
#include "telemetry.h"
#include "pid_params.h"
#include <stdlib.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define HTTP_SERVER_PORT			80
#define IP_LINK_CHECK_THREAD_STACK_SIZE			1024
#define IP_LINK_CHECK_THREAD_PRIORITY			12

/* The HTTP server has its own pool of 16 packets, so a busy web page can never
   take the packets the UDP link needs (it uses NxAppPool). */
#define HTTP_PACKET_POOL_SIZE			((DEFAULT_PAYLOAD_SIZE + sizeof(NX_PACKET)) * 16)

/* Responses are sent in pieces of this size, one packet each, so even the whole
   history (24 KB) goes through the small pool: packets are reused as they are sent. */
#define HTTP_RESPONSE_PIECE_SIZE		1024U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TX_THREAD      NxAppThread;
NX_PACKET_POOL NxAppPool;
NX_IP          NetXDuoEthIpInstance;
/* USER CODE BEGIN PV */
static TX_THREAD ipLinkCheckThread;
#if !IS_SENDER_BOARD
static NX_FTP_SERVER ftpServer;
static CHAR *ftpServerStack;
#endif

extern TX_SEMAPHORE sdMountDone;
extern FX_MEDIA        sdio_disk;

static NX_WEB_HTTP_SERVER httpServer;
static CHAR *httpServerStack;
static NX_PACKET_POOL httpPacketPool;

/* Body of one /data response, filled from the telemetry (only the HTTP server thread uses it). */
static struct
{
    INT first_seq;
    telemetry_sample_t samples[TELEMETRY_BUFFER_SIZE];
} telemetryResponse;

static NX_WEB_HTTP_SERVER_MIME_MAP app_mime_maps[] =
{
  {"css", "text/css"},
  {"svg", "image/svg+xml"},
  {"png", "image/png"},
  {"jpg", "image/jpg"},
  {"ico", "image/x-icon"},
  {"js", "text/javascript"}
};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
static VOID nx_app_thread_entry (ULONG thread_input);
/* USER CODE BEGIN PFP */
UINT ftpLogin(struct NX_FTP_SERVER_STRUCT *ftp_server_ptr, ULONG client_ip_address, UINT client_port, CHAR *name, CHAR *password, CHAR *extra_info);
UINT ftpLogout(struct NX_FTP_SERVER_STRUCT *ftp_server_ptr, ULONG client_ip_address, UINT client_port, CHAR *name, CHAR *password, CHAR *extra_info);
UINT http_request_notify(NX_WEB_HTTP_SERVER *server_ptr, UINT request_type, CHAR *resource, NX_PACKET *packet_ptr);
VOID ipLinkCheckEntry(ULONG ini);
static UINT http_send_telemetry(NX_WEB_HTTP_SERVER *server_ptr, NX_PACKET *request_ptr);
static UINT http_handle_pid(NX_WEB_HTTP_SERVER *server_ptr, UINT request_type, NX_PACKET *request_ptr);
static UINT http_send_response(NX_WEB_HTTP_SERVER *server_ptr, CHAR *status, const VOID *body, UINT body_size);
static UINT http_query_get(NX_PACKET *request_ptr, const CHAR *prefix, CHAR *value, UINT value_size);
/* USER CODE END PFP */

/**
  * @brief  Application NetXDuo Initialization.
  * @param memory_ptr: memory pointer
  * @retval int
  */
UINT MX_NetXDuo_Init(VOID *memory_ptr)
{
  UINT ret = NX_SUCCESS;
  TX_BYTE_POOL *byte_pool = (TX_BYTE_POOL*)memory_ptr;
  CHAR *pointer;

  /* USER CODE BEGIN MX_NetXDuo_MEM_POOL */
  /* USER CODE END MX_NetXDuo_MEM_POOL */

  /* USER CODE BEGIN 0 */

  /* USER CODE END 0 */

  /* Initialize the NetXDuo system. */
  nx_system_initialize();

    /* Allocate the memory for packet_pool.  */
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, NX_APP_PACKET_POOL_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {
    return TX_POOL_ERROR;
  }

  /* Create the Packet pool to be used for packet allocation,
   * If extra NX_PACKET are to be used the NX_APP_PACKET_POOL_SIZE should be increased
   */
  ret = nx_packet_pool_create(&NxAppPool, "NetXDuo App Pool", DEFAULT_PAYLOAD_SIZE, pointer, NX_APP_PACKET_POOL_SIZE);

  if (ret != NX_SUCCESS)
  {
    return NX_POOL_ERROR;
  }

    /* Allocate the memory for Ip_Instance */
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, Nx_IP_INSTANCE_THREAD_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {
    return TX_POOL_ERROR;
  }

   /* Create the main NX_IP instance */
  ret = nx_ip_create(&NetXDuoEthIpInstance, "NetX Ip instance", NX_APP_DEFAULT_IP_ADDRESS, NX_APP_DEFAULT_NET_MASK, &NxAppPool, nx_stm32_eth_driver,
                     pointer, Nx_IP_INSTANCE_THREAD_SIZE, NX_APP_INSTANCE_PRIORITY);

  if (ret != NX_SUCCESS)
  {
    return NX_NOT_SUCCESSFUL;
  }

    /* Allocate the memory for ARP */
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, DEFAULT_ARP_CACHE_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {
    return TX_POOL_ERROR;
  }

  /* Enable the ARP protocol and provide the ARP cache size for the IP instance */

  /* USER CODE BEGIN ARP_Protocol_Initialization */
  ret = nx_ip_address_set(&NetXDuoEthIpInstance, UDP_LINK_SOURCE_IP_ADDRESS, NX_APP_DEFAULT_NET_MASK);

  if (ret != NX_SUCCESS)
  {
    return NX_NOT_SUCCESSFUL;
  }
  /* USER CODE END ARP_Protocol_Initialization */

  ret = nx_arp_enable(&NetXDuoEthIpInstance, (VOID *)pointer, DEFAULT_ARP_CACHE_SIZE);

  if (ret != NX_SUCCESS)
  {
    return NX_NOT_SUCCESSFUL;
  }

  /* Enable the ICMP */

  /* USER CODE BEGIN ICMP_Protocol_Initialization */

  /* USER CODE END ICMP_Protocol_Initialization */

  ret = nx_icmp_enable(&NetXDuoEthIpInstance);

  if (ret != NX_SUCCESS)
  {
    return NX_NOT_SUCCESSFUL;
  }

  /* Enable TCP Protocol */

  /* USER CODE BEGIN TCP_Protocol_Initialization */

  /* USER CODE END TCP_Protocol_Initialization */

  ret = nx_tcp_enable(&NetXDuoEthIpInstance);

  if (ret != NX_SUCCESS)
  {
    return NX_NOT_SUCCESSFUL;
  }

  /* Enable the UDP protocol required for  DHCP communication */

  /* USER CODE BEGIN UDP_Protocol_Initialization */

  /* USER CODE END UDP_Protocol_Initialization */

  ret = nx_udp_enable(&NetXDuoEthIpInstance);

  if (ret != NX_SUCCESS)
  {
    return NX_NOT_SUCCESSFUL;
  }

   /* Allocate the memory for main thread   */
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, NX_APP_THREAD_STACK_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {
    return TX_POOL_ERROR;
  }

  /* Create the main thread */
  ret = tx_thread_create(&NxAppThread, "NetXDuo App thread", nx_app_thread_entry , 0, pointer, NX_APP_THREAD_STACK_SIZE,
                         NX_APP_THREAD_PRIORITY, NX_APP_THREAD_PRIORITY, TX_NO_TIME_SLICE, TX_AUTO_START);

  if (ret != TX_SUCCESS)
  {
    return TX_THREAD_ERROR;
  }

  /* USER CODE BEGIN MX_NetXDuo_Init */
#if !IS_SENDER_BOARD
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, 2*NX_APP_THREAD_STACK_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {

	  return TX_POOL_ERROR;
  }
  ftpServerStack = pointer;
#endif

  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, 2*NX_APP_THREAD_STACK_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {

      return TX_POOL_ERROR;
  }
  httpServerStack = pointer;

  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, HTTP_PACKET_POOL_SIZE, TX_NO_WAIT) != TX_SUCCESS)
  {
      return TX_POOL_ERROR;
  }

  ret = nx_packet_pool_create(&httpPacketPool, "HTTP server pool", DEFAULT_PAYLOAD_SIZE, pointer, HTTP_PACKET_POOL_SIZE);

  if (ret != NX_SUCCESS)
  {
      return NX_POOL_ERROR;
  }

  /* Allocate the memory for IP link check thread   */
    if (tx_byte_allocate(byte_pool, (VOID **) &pointer, NX_APP_THREAD_STACK_SIZE, TX_NO_WAIT) != TX_SUCCESS)
    {
      return TX_POOL_ERROR;
    }

    /* Create the IP link check thread */
	ret = tx_thread_create(&ipLinkCheckThread, "IP link check thread", ipLinkCheckEntry , 0, pointer, IP_LINK_CHECK_THREAD_STACK_SIZE,
						 IP_LINK_CHECK_THREAD_PRIORITY, IP_LINK_CHECK_THREAD_PRIORITY, TX_NO_TIME_SLICE, TX_AUTO_START);

	if (ret != TX_SUCCESS)
	{
	return TX_THREAD_ERROR;
	}


  /* USER CODE END MX_NetXDuo_Init */

  return ret;
}

/**
* @brief  Main thread entry.
* @param thread_input: ULONG user argument used by the thread entry
* @retval none
*/
static VOID nx_app_thread_entry (ULONG thread_input)
{
  /* USER CODE BEGIN Nx_App_Thread_Entry 0 */

	UINT ret;
	
	// waiting for SD card mount and then start the FTP server
	ret = tx_semaphore_get(&sdMountDone, TX_WAIT_FOREVER);
	if (ret == TX_SUCCESS)
	{
#if !IS_SENDER_BOARD
		// FTP server runs only on the receiver board, its priority is NX_FTP_SERVER_PRIORITY (nx_user.h)
		ret =  nx_ftp_server_create(&ftpServer, "FTP Server Instance", &NetXDuoEthIpInstance,
										  &sdio_disk, ftpServerStack, 2*NX_APP_THREAD_STACK_SIZE, &NxAppPool,
										  ftpLogin, ftpLogout);

		if (ret != NX_SUCCESS)
		{
			printf("FTP server create error. %02X\n", ret);
		}
		else if (nx_ftp_server_start(&ftpServer) == NX_SUCCESS)
		{
			printf("FTP server started.\n");
		}
#endif

		// create webserver
		ret = nx_web_http_server_create(&httpServer, "HTTP server", &NetXDuoEthIpInstance, HTTP_SERVER_PORT,
				&sdio_disk, (VOID *) httpServerStack, 2*NX_APP_THREAD_STACK_SIZE, &httpPacketPool,
				NULL, http_request_notify);

		if (ret != NX_SUCCESS)
		{
			printf("HTTP server create error. %02X\n", ret);
		}

		ret = nx_web_http_server_mime_maps_additional_set(&httpServer,&app_mime_maps[0], 6);

		if (nx_web_http_server_start(&httpServer) == NX_SUCCESS)
		{
			printf("HTTP server started.\n");
		}
	}

  /* USER CODE END Nx_App_Thread_Entry 0 */

}
/* USER CODE BEGIN 1 */
UINT ftpLogin(struct NX_FTP_SERVER_STRUCT *ftp_server_ptr, ULONG client_ip_address, UINT client_port, CHAR *name, CHAR *password, CHAR *extra_info)
{
	// we will accept all login attempts regardless the login and password
	return NX_SUCCESS;
}

UINT ftpLogout(struct NX_FTP_SERVER_STRUCT *ftp_server_ptr, ULONG client_ip_address, UINT client_port, CHAR *name, CHAR *password, CHAR *extra_info)
{
	return NX_SUCCESS;
}

UINT http_request_notify(NX_WEB_HTTP_SERVER *server_ptr,
                       UINT request_type,
                       CHAR *resource,
                       NX_PACKET *packet_ptr)
{
     if (!(request_type == NX_WEB_HTTP_SERVER_GET_REQUEST || request_type == NX_WEB_HTTP_SERVER_POST_REQUEST))
    {
    	 return NX_SUCCESS;
    }

    if ((strcmp(resource, "/") == 0) || (strcmp(resource, "/index.htm") == 0))
    {
        strcpy(resource, "/index.html");
        return NX_SUCCESS;
    }

    if ((request_type == NX_WEB_HTTP_SERVER_GET_REQUEST) && (strcmp(resource, "/data") == 0))
    {
        return http_send_telemetry(server_ptr, packet_ptr);
    }

    if (strcmp(resource, "/pid") == 0)
    {
        return http_handle_pid(server_ptr, request_type, packet_ptr);
    }

    return NX_SUCCESS;
}

/**
 * @brief  Answers GET /data?since=N with the telemetry samples newer than N.
 *
 * Response body (application/octet-stream) is an array of little-endian
 * int32: the seq of the first sample, then three values per sample
 * (actual_deg, requested_deg, pwm_permille), see telemetry.h. Without since,
 * or when since is not kept anymore, the whole history is returned.
 */
static UINT http_send_telemetry(NX_WEB_HTTP_SERVER *server_ptr, NX_PACKET *request_ptr)
{
    CHAR  text[16];
    ULONG since = 0;
    ULONG first_seq;
    UINT  count;

    if (http_query_get(request_ptr, "since=", text, sizeof(text)) == NX_SUCCESS)
    {
        since = strtoul(text, NULL, 10);
    }

    count = telemetry_read(since, telemetryResponse.samples, &first_seq);
    telemetryResponse.first_seq = (INT) first_seq;

    return http_send_response(server_ptr, NX_WEB_HTTP_STATUS_OK, &telemetryResponse,
            sizeof(telemetryResponse.first_seq) + count * sizeof(telemetry_sample_t));
}

/**
 * @brief  Reads one gain of POST /pid, e.g. prefix "kp=" for ?kp=1.5.
 *
 * @retval NX_SUCCESS  *gain holds the value.
 * @retval other       The parameter is missing or is not a number.
 */
static UINT http_query_gain(NX_PACKET *request_ptr, const CHAR *prefix, float *gain)
{
    CHAR  text[24];
    CHAR *end;

    if ((http_query_get(request_ptr, prefix, text, sizeof(text)) != NX_SUCCESS) || (text[0] == '\0'))
    {
        return NX_WEB_HTTP_NOT_FOUND;
    }

    *gain = strtof(text, &end);
    return (*end == '\0') ? NX_SUCCESS : NX_WEB_HTTP_ERROR;
}

/**
 * @brief  GET /pid returns the PID gains, POST /pid?kp=..&ki=..&kd=.. sets them.
 *
 * POST needs all three gains, finite and >= 0, otherwise it answers
 * 400 Bad Request and changes nothing. Every answer (also 400) carries the
 * gains the board holds after the request: three little-endian float32 (kp, ki, kd).
 */
static UINT http_handle_pid(NX_WEB_HTTP_SERVER *server_ptr, UINT request_type, NX_PACKET *request_ptr)
{
    pid_params_t params;
    CHAR        *status = NX_WEB_HTTP_STATUS_OK;

    if ((request_type == NX_WEB_HTTP_SERVER_POST_REQUEST)
        && ((http_query_gain(request_ptr, "kp=", &params.kp) != NX_SUCCESS)
            || (http_query_gain(request_ptr, "ki=", &params.ki) != NX_SUCCESS)
            || (http_query_gain(request_ptr, "kd=", &params.kd) != NX_SUCCESS)
            || (pid_params_set(&params) != TX_SUCCESS)))
    {
        status = NX_WEB_HTTP_STATUS_BAD_REQUEST;
    }

    pid_params_get(&params);
    return http_send_response(server_ptr, status, &params, sizeof(params));
}

/**
 * @brief  Sends a whole binary response from the request notify callback:
 *         the header, then the body in pieces of HTTP_RESPONSE_PIECE_SIZE.
 *
 * @return  NX_WEB_HTTP_CALLBACK_COMPLETED once the header is sent, when sending
 *          the body fails, the client gets a short body and simply asks again.
 *          Any other value (nothing sent yet) makes the server answer 500.
 */
static UINT http_send_response(NX_WEB_HTTP_SERVER *server_ptr, CHAR *status, const VOID *body, UINT body_size)
{
    const UCHAR *data = body;
    NX_PACKET   *header_ptr;
    UINT         offset;
    UINT         length;
    UINT         ret;

    ret = nx_web_http_server_callback_generate_response_header(server_ptr, &header_ptr, status,
            body_size, "application/octet-stream", "Cache-Control: no-store\r\n");
    if (ret != NX_SUCCESS)
    {
        return ret;
    }

    ret = nx_web_http_server_callback_packet_send(server_ptr, header_ptr);
    if (ret != NX_SUCCESS)
    {
        nx_packet_release(header_ptr);
        return ret;
    }

    for (offset = 0; (offset < body_size) && (ret == NX_SUCCESS); offset += length)
    {
        length = body_size - offset;
        if (length > HTTP_RESPONSE_PIECE_SIZE)
        {
            length = HTTP_RESPONSE_PIECE_SIZE;
        }

        /* Waits for a free packet of the HTTP pool, releases it on failure. */
        ret = nx_web_http_server_callback_data_send(server_ptr, (VOID *) &data[offset], length);
    }

    return NX_WEB_HTTP_CALLBACK_COMPLETED;
}

/**
 * @brief  Finds the query parameter starting with prefix (e.g. "since=")
 *         and copies the rest of it to value.
 *
 * @retval NX_SUCCESS             value holds the text after prefix.
 * @retval NX_WEB_HTTP_NOT_FOUND  No such parameter.
 */
static UINT http_query_get(NX_PACKET *request_ptr, const CHAR *prefix, CHAR *value, UINT value_size)
{
    CHAR query[32];
    UINT query_size;
    UINT prefix_length = strlen(prefix);
    UINT i;

    for (i = 0; nx_web_http_server_query_get(request_ptr, i, query, &query_size, sizeof(query) - 1) == NX_SUCCESS; i++)
    {
        if ((strncmp(query, prefix, prefix_length) == 0) && ((query_size - prefix_length) < value_size))
        {
            strcpy(value, &query[prefix_length]);
            return NX_SUCCESS;
        }
    }

    return NX_WEB_HTTP_NOT_FOUND;
}

VOID ipLinkCheckEntry(ULONG ini)
{
	while (1)
	{
		ULONG actual_status;
		UINT ret;

		ret = nx_ip_interface_status_check(&NetXDuoEthIpInstance, 0, NX_IP_LINK_ENABLED, &actual_status, APP_TICKS_PER_SECOND / 10);

		if (ret == TX_SUCCESS && actual_status == NX_IP_LINK_ENABLED)
		{
			nx_ip_driver_direct_command(&NetXDuoEthIpInstance, NX_LINK_ENABLE, &actual_status);
		}


		tx_thread_sleep(APP_TICKS_PER_SECOND);
	}
}
/* USER CODE END 1 */
