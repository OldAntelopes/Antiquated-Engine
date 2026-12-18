#ifndef OPENDMX_H
#define OPENDMX_H


//#define INCLUDE_FTD2XX

#ifdef INCLUDE_FTD2XX

//required for DLL loading and some data types
#include <windows.h>

//FTDI library
#include "FTD2XX.H"

#define 	DMX_BUFFER_SIZE		513

// The writer thread sends the whole universe continuously, one frame per interval (about 38 a second). A full frame (start code
// + 512 channels at 250kbaud) takes about 23ms on the wire, so this can't be any lower : the margin covers USB latency
#define		DMX_FRAME_INTERVAL_MS	26

#include "../Mutex.h"

//class OpenDMX based on C# code
class OpenDMX
{
public:
	OpenDMX(bool isVerbose);
	
	void		Shutdown();
	
	bool start();
	void printErrorCode( int res ); 
	void setDMXValue(int channel, unsigned char value);
	void zerosDMXValue();
	void writeData();
	int write(); 
	bool initOpenDMX();
	bool	IsDirty() { return m_bBufferDirty; }
	void	GetDeviceInfo();


private:

	static long	ReadingProcStatic(long);
	static long WritingProcStatic(long);

	long	ReadingProc(long);
	long	WritingProc(long);

	void	WaitForFrameToFinish( ULONGLONG ullFrameStartMicroseconds );
	void	SendFrame();

	BYTE m_activeBuffer[DMX_BUFFER_SIZE];
	BYTE m_pendingWriteBuffer[DMX_BUFFER_SIZE];		// The copy the writer thread is sending

	CRITICAL_SECTION	m_BufferCriticalSection;		// Guards m_activeBuffer, which the main thread sets
	volatile bool		m_bWriterThreadRunning = false;
	volatile bool		m_bReaderThreadRunning = false;

	int bufferLength; 
	FT_HANDLE m_FThandle; 
	bool done; 
	bool connected; 
	bool  m_bBufferDirty = false;
	DWORD bytesWritten;
	FT_STATUS status;
	HINSTANCE m_dllHandle;

	unsigned char bits_8; 
	unsigned char stop_bits_2; 
	unsigned char parity_none; 
	unsigned short flow_none; 
	unsigned long purge_rx; 
	unsigned long purge_tx; 
	bool verbose; //controls output. set to true for debugging
};


#endif // #ifdef INCLUDE_FTD2XX

#endif