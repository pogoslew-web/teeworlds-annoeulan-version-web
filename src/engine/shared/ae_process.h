/* AnnoeuLan Edition - programs next to this one, used by the server window */
#ifndef ENGINE_SHARED_AE_PROCESS_H
#define ENGINE_SHARED_AE_PROCESS_H

enum
{
	AE_PIPE_LINE=512,
	AE_PIPE_LINES=512,
};

// Reads lines in a thread, so nobody ever has to wait for the other side of a pipe
class CAeLineReader
{
	void *m_pThread;
	void *m_pLock;
	volatile bool m_Closed;
	long long m_Handle;
	char (*m_paaLines)[AE_PIPE_LINE];
	int m_First;
	int m_Num;

	void Add(const char *pLine);
	static void Thread(void *pUser);

public:
	CAeLineReader();
	~CAeLineReader();

	void Open(long long Handle);
	void Close(); // only after the other side is gone
	bool Read(char *pLine, int Size);
	bool Closed() const { return m_Closed; }
};

// A program out of the directory of this program. With pipes the program is hidden and
// doesn't live longer than this one.
class CAeProcess
{
	long long m_Process;
	long long m_Job;
	long long m_Write;
	bool m_Running;
	int m_ExitCode;
	CAeLineReader m_Reader;

	void Cleanup();

public:
	CAeProcess();
	~CAeProcess() { Stop(0); }

	bool Start(const char *pProgram, const char *const *ppArgs, int NumArgs);
	bool Running(); // has to be called regularly
	int ExitCode() const { return m_ExitCode; }
	bool WriteLine(const char *pLine);
	bool ReadLine(char *pLine, int Size) { return m_Reader.Read(pLine, Size); }
	void RequestStop(); // closes the pipe, the program ends by itself
	void Stop(int Milliseconds); // waits for the end, then forces it

	// starts an independent program
	static bool Launch(const char *pProgram, const char *const *ppArgs, int NumArgs);
};

// the other side: takes over the standard input and output
class CAeParentPipe
{
	long long m_Write;
	bool m_Open;
	CAeLineReader m_Reader;

public:
	CAeParentPipe() : m_Write(-1), m_Open(false) {}
	bool Open(); // has to be called before the first output
	bool IsOpen() const { return m_Open; }
	bool ParentGone() const { return m_Reader.Closed(); }
	bool ReadLine(char *pLine, int Size) { return m_Reader.Read(pLine, Size); }
	void WriteLine(const char *pLine);
};

// IPv4 addresses of this computer, the ones of local networks first
int AeLocalAddresses(char (*paaAddresses)[32], int Max);

#endif
