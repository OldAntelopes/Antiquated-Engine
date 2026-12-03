#ifndef TCP_CONNECTIONS_H
#define	TCP_CONNECTIONS_H


typedef	int(*NetworkConnectionMessageReceiveHandler)( unsigned char* );

class TCPConnections
{
public:
	static int	InitialiseTCPListener( ushort uwPort );
	static int	InitialiseTCPListener( ushort uwPort, unsigned long ulBindAddress );		// address in network byte order
	// Another listening socket beside the first (up to 3 more), feeding the same connections. -1 on failure
	static int	AddTCPListener( ushort uwPort, unsigned long ulBindAddress );

	static void	Update( void );

	static void	ShutdownTCP( void );

private:

	static void	UpdateNewTCPConnections( void );


};


enum eHeaderFlags
{
	NO_FLAGS = 0,
	CLOSE_CONNECTION = 0x1,
	CONTENT_TYPE_TEXT = 0x2,
	CONTENT_TYPE_JSON = 0x4,
};

extern void	TcpConnectionSendHTTPResponse( SOCKET hSocket, int nResponseCode, const char* szBody, int nBodyLen, eHeaderFlags flags = NO_FLAGS );

enum
{
	TCPSOCKET_ERROR_DISCONNECT = -1,
};

extern int		TCPSocketGetRequestLine( SOCKET hSocket, char* recvBuff, int size);


#endif
