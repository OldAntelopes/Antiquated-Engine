#include <stdio.h>
#include <stdint.h>
#include <UnivSocket.h>

#include "../tcp4u/tcp4u.h"

#include <StandardDef.h>


#include "WebServerConnectionManager.h"
#include "WebServerTCPConnections.h"


SOCKET		m_WebServerListenSocket;
unsigned int		m_hWebServerConnectionListenThread;
volatile BOOL		m_bWebServerNetworkThreadShutdown = FALSE;
volatile BOOL		m_bWebServerNewTCPConnectionsPending = FALSE;


SOCKET		m_WebServerPendingNewConnection = 0;		// TODO - will need more of these..

// Extra listening sockets (TCPConnections::AddTCPListener): one web server answering on more than one port. Each
// has its own accept thread and pending connection; the first listener above is unchanged
#define		WEBSERVER_MAX_EXTRA_LISTENERS		3

typedef struct
{
	SOCKET				hListenSocket;
	unsigned int		hListenThread;
	volatile BOOL		bPending;
	SOCKET				hPendingConnection;
	BOOL				bOpen;
} WEBSERVER_EXTRA_LISTENER;

static WEBSERVER_EXTRA_LISTENER		msaxWebServerExtraListeners[ WEBSERVER_MAX_EXTRA_LISTENERS ];

static long	WebServerTCPExtraListenThread( long lParam )
{
WEBSERVER_EXTRA_LISTENER*	pxListener = (WEBSERVER_EXTRA_LISTENER*)( (intptr_t)lParam );
SOCKET		xNewConnection;
int		ret;
BOOL	bHasErrored = FALSE;

	do
	{
		if ( pxListener->bPending == FALSE )
		{
			ret = TcpAccept( &xNewConnection, pxListener->hListenSocket, 1, NULL );
			if ( ret == TCP4U_SUCCESS )
			{
				pxListener->hPendingConnection = xNewConnection;
				pxListener->bPending = TRUE;
			}
			else if ( ret != TCP4U_TIMEOUT )
			{
				bHasErrored = TRUE;
			}
		}
		SysSleep( 10 );
	} while ( ( bHasErrored == FALSE ) && ( m_bWebServerNetworkThreadShutdown == FALSE ) );

	return( 0 );
}


long	WebServerTCPListenThread(long lParam)
{ 
SOCKET		xNewConnection;
int		ret;
BOOL	bHasErrored = FALSE;

	do
	{
		// Only process one connection at a time
		if ( m_bWebServerNewTCPConnectionsPending == FALSE )
		{
			ret = TcpAccept(&xNewConnection, m_WebServerListenSocket, 1, NULL);

			// If we've got a new TCP connection comin in
			if ( ret == TCP4U_SUCCESS )
			{
		//		xNewConnection
				m_WebServerPendingNewConnection = xNewConnection;
				m_bWebServerNewTCPConnectionsPending = TRUE;
//				printf("TCP connection created!\n");
			}

			if ( ( ret != TCP4U_SUCCESS ) &&
				 ( ret != TCP4U_TIMEOUT ) )
			{
				bHasErrored = TRUE;
			}
		}
		SysSleep( 10 );
		
	} while ( ( bHasErrored == FALSE ) && ( m_bWebServerNetworkThreadShutdown == FALSE ) );

	return( 0 );
}


static void	WebServerTakeNewTCPConnection( SOCKET hNewConnection )
{
ClientConnection*		pNewConnection;
char StationName[64];
DWORD	dwAddress;
uint32 ulIPAddress;

	TcpGetRemoteID (hNewConnection, StationName, sizeof StationName, &dwAddress);
	ulIPAddress = *((uint32*)&dwAddress);
	pNewConnection = WebServerConnectionManager::Get().DecodeNewTCPConnection(ulIPAddress);

	if ( pNewConnection )
	{
		pNewConnection->SetTcpSocket( hNewConnection );
	}
	else
	{
		// TODO -
		// Error getting a ClientConnection class... we should terminate the pendingNewConnection SOCKET here

	}
}

void	TCPConnections::UpdateNewTCPConnections( void )
{
	WebServerTakeNewTCPConnection( m_WebServerPendingNewConnection );
	m_bWebServerNewTCPConnectionsPending = FALSE;
	m_WebServerPendingNewConnection = 0;

}

void	TCPConnections::ShutdownTCP( void )
{
int		nLoop;

	TcpAbort();

	m_bWebServerNetworkThreadShutdown = TRUE;
	SysSleep(20);

	TcpClose ( &m_WebServerListenSocket );
	for ( nLoop = 0; nLoop < WEBSERVER_MAX_EXTRA_LISTENERS; nLoop++ )
	{
		if ( msaxWebServerExtraListeners[ nLoop ].bOpen == TRUE )
		{
			TcpClose( &msaxWebServerExtraListeners[ nLoop ].hListenSocket );
			msaxWebServerExtraListeners[ nLoop ].bOpen = FALSE;
		}
	}
	Tcp4uCleanup();
}

//------------------------------------------------------------------
// AddTCPListener
//   Another listening socket beside InitialiseTCPListener's (call that
//   first), feeding the same connections and request handlers: one web
//   server on more than one port. -1 if the port won't open or all
//   WEBSERVER_MAX_EXTRA_LISTENERS are in use
//------------------------------------------------------------------
int	TCPConnections::AddTCPListener( ushort uwPort, unsigned long ulBindAddress )
{
int		nLoop;
int		ret;

	for ( nLoop = 0; nLoop < WEBSERVER_MAX_EXTRA_LISTENERS; nLoop++ )
	{
	WEBSERVER_EXTRA_LISTENER*	pxListener = &msaxWebServerExtraListeners[ nLoop ];

		if ( pxListener->bOpen == FALSE )
		{
			ret = TcpGetListenSocketOnAddress( &pxListener->hListenSocket, NULL, &uwPort, 4, ulBindAddress );
			if ( ret != TCP4U_SUCCESS )
			{
				SysDebugPrint( "ERROR: TCP listen socket bind failed on %d\n", uwPort );
				return( -1 );
			}
			pxListener->bPending = FALSE;
			pxListener->hPendingConnection = 0;
			pxListener->bOpen = TRUE;
			pxListener->hListenThread = SysCreateThread( WebServerTCPExtraListenThread, (void*)( pxListener ), 0, 0 );
			return( 1 );
		}
	}
	return( -1 );
}

int	TCPConnections::InitialiseTCPListener( ushort uwPort )
{
	return( InitialiseTCPListener( uwPort, htonl( INADDR_ANY ) ) );
}

//------------------------------------------------------------------
// InitialiseTCPListener
//   As above, listening on one local address (network byte order),
//   e.g. htonl( INADDR_LOOPBACK ) for this machine only
//------------------------------------------------------------------
int	TCPConnections::InitialiseTCPListener( ushort uwPort, unsigned long ulBindAddress )
{
int		ret;

	Tcp4uInit();

	ret = TcpGetListenSocketOnAddress (&m_WebServerListenSocket, NULL, &uwPort, 4, ulBindAddress);
	if ( ret == TCP4U_SUCCESS )
	{
//		SysDebugPrint("BasicHTTP TCP listen socket open on %d\n", uwPort );
		m_hWebServerConnectionListenThread = SysCreateThread( WebServerTCPListenThread, NULL, 0, 0 );
		return( 1 );
	}
	else
	{
		SysDebugPrint("ERROR: TCP listen socket bind failed on %d\n", uwPort );
		return( -1 );
	}
}


void	TCPConnections::Update( void )
{
int		nLoop;

	if ( m_bWebServerNewTCPConnectionsPending )
	{
		UpdateNewTCPConnections();
	}

	for ( nLoop = 0; nLoop < WEBSERVER_MAX_EXTRA_LISTENERS; nLoop++ )
	{
	WEBSERVER_EXTRA_LISTENER*	pxListener = &msaxWebServerExtraListeners[ nLoop ];

		if ( pxListener->bPending == TRUE )
		{
			WebServerTakeNewTCPConnection( pxListener->hPendingConnection );
			pxListener->hPendingConnection = 0;
			pxListener->bPending = FALSE;
		}
	}
}

//------------------------------------------------------------------

int		TCPSocketGetRequestLine( SOCKET hSocket, char* recvBuff, int size)
{
char	c = 0;
int		ret;
char*	pcOutRunner = recvBuff;
char*	pcBuffEnd = recvBuff + size - 1;
int		nBytesReceived = 0;
int		error;

#ifdef WIN32
    ret = recv( hSocket, &c, 1, MSG_PEEK );
#else
    ret = recv( hSocket, &c, 1, MSG_PEEK | MSG_DONTWAIT );
#endif

	// 0 is the other end closing the connection. It sets no error code, so a stale EWOULDBLOCK left from an
	// earlier call made it look like "no data yet", and the socket was kept for the 60 second timeout
	if ( ret == 0 )
	{
		return( TCPSOCKET_ERROR_DISCONNECT );
	}

	// Messages have been returned
	if ( ret > 0 )
	{
		if ( c == '\n' )
		{
			ret = recv( hSocket, &c, 1, 0 );
			nBytesReceived++;
		}
		
		while ( ( pcOutRunner < pcBuffEnd ) && 
				( c != '\n') )
		{
			ret = recv( hSocket, &c, 1, 0 );
			nBytesReceived++;

			if ( nBytesReceived == size )
			{
				printf( "ERROR: Recv buffer not big enough!!!\n" );
				return( 0 );
			}

			if ( ret > 0 )
			{
				if ( c == '\r')
				{
					ret = recv( hSocket, &c, 1, MSG_PEEK );
					if ( (ret > 0) && 
						 (c == '\n') )
					{
						ret = recv( hSocket, &c, 1, 0 );
					}
					else
					{
						 c = '\n';
					}
				}		
			}
			else
			{
				c = '\n';
			}
			*pcOutRunner = c;
			pcOutRunner++;
		}	// end while

		*pcOutRunner = 0;
		pcOutRunner++;

		return( pcOutRunner - recvBuff );
	}

#ifdef WIN32
	error = WSAGetLastError();
	if ( error == WSAEWOULDBLOCK )
	{
		return( 0 );
	}
#else
	if ( ( errno == EWOULDBLOCK ) ||
		 ( errno == EAGAIN ) )
	{
		return( 0 );
	}
#endif
	return( TCPSOCKET_ERROR_DISCONNECT );
}


void	TcpConnectionSendHTTPResponse( SOCKET hSocket, int nResponseCode, const char* szBody, int nBodyLen, eHeaderFlags flags  )
{
char	buf[256];

	switch( nResponseCode )
	{
	case 200:
		sprintf(buf, "HTTP/1.1 200 OK\r\n");
		break;
	case 201:
		sprintf(buf, "HTTP/1.1 201 Created\r\n");
		break;
	case 202:
		sprintf(buf, "HTTP/1.1 202 Accepted\r\n");
		break;
	case 204:
		sprintf(buf, "HTTP/1.1 204 No Content\r\n");
		break;
	case 400:
		sprintf(buf, "HTTP/1.1 400 Bad Request\r\n");
		break;
	case 401:
		sprintf(buf, "HTTP/1.1 401 Unauthorized\r\n");
		break;
	case 402:
		sprintf(buf, "HTTP/1.1 402 Payment Required\r\n");
		break;
	case 403:
		sprintf(buf, "HTTP/1.1 403 Forbidden\r\n");
		break;
	case 404:
		sprintf(buf, "HTTP/1.1 404 Not Found\r\n");
		break;
	case 405:
		sprintf(buf, "HTTP/1.1 405 Error\r\n");
		break;
	case 408:
		sprintf(buf, "HTTP/1.1 408 Request Timeout\r\n");
		break;
	case 500:
		sprintf(buf, "HTTP/1.1 500 Internal Server Error\r\n");
		break;
	case 501:
		sprintf(buf, "HTTP/1.1 501 Not Implemented\r\n");
		break;
	case 503:
		sprintf(buf, "HTTP/1.1 503 Service Unavailable\r\n");
		break;
	default:
		sprintf(buf, "HTTP/1.1 %d\r\n", nResponseCode );
		break;
	}
	
	send( hSocket, buf, strlen(buf), 0);

	sprintf(buf, "Content-Length: %d\r\n", nBodyLen);
	send( hSocket, buf, strlen(buf), 0);

	if ( flags & CONTENT_TYPE_TEXT )
	{
		sprintf(buf, "Content-Type: text/html\r\n" );
		send( hSocket, buf, strlen(buf), 0);
	}
	else if ( flags & CONTENT_TYPE_JSON )
	{
		sprintf(buf, "Content-Type: application/json\r\n" );
		send( hSocket, buf, strlen(buf), 0);
	}
	
	if ( ( flags & CLOSE_CONNECTION ) ||
		 ( nResponseCode != 200 ) )
	{
		sprintf(buf, "Connection: close\r\n" );
		send( hSocket, buf, strlen(buf), 0);
	}
	else
	{
		 sprintf(buf, "Connection: keep-alive\r\n" );
		 send( hSocket, buf, strlen(buf), 0);
	}
	// end headers
	sprintf(buf, "\r\n");
	send( hSocket, buf, strlen(buf), 0);

	if ( nBodyLen > 0 )
	{
		send( hSocket, szBody, nBodyLen, 0);
	}
}
