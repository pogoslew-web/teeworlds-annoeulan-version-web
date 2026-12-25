/* AnnoeuLan Edition - programs next to this one, used by the server window */
#include <base/detect.h>

#if defined(CONF_FAMILY_WINDOWS)
	#undef _WIN32_WINNT
	#define _WIN32_WINNT 0x0601
	#include <winsock2.h>
	#include <ws2tcpip.h>
	#include <windows.h>
#else
	#include <arpa/inet.h>
	#include <fcntl.h>
	#include <ifaddrs.h>
	#include <net/if.h>
	#include <netinet/in.h>
	#include <signal.h>
	#include <sys/wait.h>
	#include <unistd.h>
	#include <errno.h>
	#if defined(CONF_PLATFORM_MACOSX)
		#include <mach-o/dyld.h>
	#endif
#endif
#include <stdio.h>
#include <stdlib.h>

#include <base/system.h>

#include "ae_process.h"

//////////////////////////////////////////////////
// raw handles
//////////////////////////////////////////////////
static int RawRead(long long Handle, char *pData, int Size)
{
#if defined(CONF_FAMILY_WINDOWS)
	DWORD Num = 0;
	return ReadFile((HANDLE)(intptr_t)Handle, pData, Size, &Num, 0) ? (int)Num : -1;
#else
	ssize_t Num;
	do
		Num = read((int)Handle, pData, Size);
	while(Num < 0 && errno == EINTR);
	return (int)Num;
#endif
}

static bool RawWriteLine(long long Handle, const char *pLine)
{
	char aBuf[AE_PIPE_LINE+1];
	str_copy(aBuf, pLine, AE_PIPE_LINE);
	int Size = str_length(aBuf);
	aBuf[Size++] = '\n';
	const char *pData = aBuf;
	while(Size > 0)
	{
#if defined(CONF_FAMILY_WINDOWS)
		DWORD Num = 0;
		if(!WriteFile((HANDLE)(intptr_t)Handle, pData, Size, &Num, 0) || Num == 0)
			return false;
#else
		ssize_t Num = write((int)Handle, pData, Size);
		if(Num < 0 && errno == EINTR)
			continue;
		if(Num <= 0)
			return false;
#endif
		pData += Num;
		Size -= (int)Num;
	}
	return true;
}

static void RawClose(long long *pHandle)
{
	if(*pHandle == -1)
		return;
#if defined(CONF_FAMILY_WINDOWS)
	CloseHandle((HANDLE)(intptr_t)*pHandle);
#else
	close((int)*pHandle);
#endif
	*pHandle = -1;
}

//////////////////////////////////////////////////
// line reader
//////////////////////////////////////////////////
CAeLineReader::CAeLineReader()
{
	m_pThread = 0;
	m_pLock = 0;
	m_Closed = false;
	m_Handle = -1;
	m_paaLines = 0;
	m_First = 0;
	m_Num = 0;
}

CAeLineReader::~CAeLineReader()
{
	// a thread that still waits for data is left alone, it ends with the program
	if(m_pThread && m_Closed)
		Close();
}

void CAeLineReader::Add(const char *pLine)
{
	lock_wait((LOCK)m_pLock);
	if(m_Num == AE_PIPE_LINES) // drop the oldest one
	{
		m_First = (m_First+1)%AE_PIPE_LINES;
		m_Num--;
	}
	str_copy(m_paaLines[(m_First+m_Num)%AE_PIPE_LINES], pLine, AE_PIPE_LINE);
	m_Num++;
	lock_unlock((LOCK)m_pLock);
}

void CAeLineReader::Thread(void *pUser)
{
	CAeLineReader *pThis = (CAeLineReader *)pUser;
	char aBuf[1024];
	char aLine[AE_PIPE_LINE];
	int Length = 0;
	int Num;
	while((Num = RawRead(pThis->m_Handle, aBuf, sizeof(aBuf))) > 0)
	{
		for(int i = 0; i < Num; i++)
		{
			if(aBuf[i] == '\n')
			{
				aLine[Length] = 0;
				pThis->Add(aLine);
				Length = 0;
			}
			else if(aBuf[i] != '\r' && Length < (int)sizeof(aLine)-1)
				aLine[Length++] = aBuf[i];
		}
	}
	pThis->m_Closed = true;
}

void CAeLineReader::Open(long long Handle)
{
	m_Handle = Handle;
	m_Closed = false;
	m_First = m_Num = 0;
	m_paaLines = (char (*)[AE_PIPE_LINE])mem_alloc(AE_PIPE_LINES*AE_PIPE_LINE, 1);
	m_pLock = (void *)lock_create();
	m_pThread = thread_init(Thread, this);
}

void CAeLineReader::Close()
{
	if(!m_pThread)
		return;
	thread_wait(m_pThread);
	thread_destroy(m_pThread);
	m_pThread = 0;
	lock_destroy((LOCK)m_pLock);
	m_pLock = 0;
	mem_free(m_paaLines);
	m_paaLines = 0;
	m_Num = 0;
	RawClose(&m_Handle);
}

bool CAeLineReader::Read(char *pLine, int Size)
{
	if(!m_pLock)
		return false;
	lock_wait((LOCK)m_pLock);
	const bool Found = m_Num > 0;
	if(Found)
	{
		str_copy(pLine, m_paaLines[m_First], Size);
		m_First = (m_First+1)%AE_PIPE_LINES;
		m_Num--;
	}
	lock_unlock((LOCK)m_pLock);
	return Found;
}

//////////////////////////////////////////////////
// process
//////////////////////////////////////////////////
#if defined(CONF_FAMILY_WINDOWS)
// makes "path\program.exe" "argument" ..., arguments must not contain quotes
static bool BuildCommand(const char *pProgram, const char *const *ppArgs, int NumArgs, WCHAR *pPath, WCHAR *pDir, WCHAR *pCommand, int Size)
{
	WCHAR aDir[MAX_PATH*4];
	DWORD Length = GetModuleFileNameW(0, aDir, sizeof(aDir)/sizeof(aDir[0]));
	if(!Length || Length >= sizeof(aDir)/sizeof(aDir[0]))
		return false;
	while(Length > 0 && aDir[Length-1] != L'\\' && aDir[Length-1] != L'/')
		Length--;
	aDir[Length] = 0;

	WCHAR aProgram[64];
	if(!MultiByteToWideChar(CP_UTF8, 0, pProgram, -1, aProgram, 64) || (int)Length+80 > Size)
		return false;
	lstrcpyW(pDir, aDir);
	lstrcpyW(pPath, aDir);
	lstrcatW(pPath, aProgram);
	lstrcatW(pPath, L".exe");

	int Pos = 0;
	pCommand[Pos++] = L'"';
	lstrcpyW(pCommand+Pos, pPath);
	Pos += lstrlenW(pPath);
	pCommand[Pos++] = L'"';
	for(int i = 0; i < NumArgs; i++)
	{
		if(str_find(ppArgs[i], "\"") || str_find(ppArgs[i], "\\") || Pos+4 >= Size)
			return false;
		pCommand[Pos++] = L' ';
		pCommand[Pos++] = L'"';
		int Num = MultiByteToWideChar(CP_UTF8, 0, ppArgs[i], -1, pCommand+Pos, Size-Pos-2);
		if(!Num)
			return false;
		Pos += Num-1;
		pCommand[Pos++] = L'"';
	}
	pCommand[Pos] = 0;
	return true;
}
enum { COMMAND_SIZE=4096 };
#else
static void ChildExec(const char *pProgram, const char *const *ppArgs, int NumArgs)
{
	// next to this program
	char aPath[1024];
	#if defined(CONF_PLATFORM_MACOSX)
		uint32_t Size = sizeof(aPath)-1;
		int Length = _NSGetExecutablePath(aPath, &Size) == 0 ? str_length(aPath) : 0;
	#else
		int Length = (int)readlink("/proc/self/exe", aPath, sizeof(aPath)-1);
	#endif
	if(Length < 0)
		Length = 0;
	while(Length > 0 && aPath[Length-1] != '/')
		Length--;
	aPath[Length] = 0;
	if(!Length)
		str_copy(aPath, "./", sizeof(aPath));
	str_append(aPath, pProgram, sizeof(aPath));

	const char *apArgs[16];
	int Num = 0;
	apArgs[Num++] = aPath;
	for(int i = 0; i < NumArgs && Num < 15; i++)
		apArgs[Num++] = ppArgs[i];
	apArgs[Num] = 0;
	execv(aPath, (char *const *)apArgs);
	_exit(127);
}
#endif

CAeProcess::CAeProcess()
{
	m_Process = -1;
	m_Job = -1;
	m_Write = -1;
	m_Running = false;
	m_ExitCode = 0;
}

bool CAeProcess::Start(const char *pProgram, const char *const *ppArgs, int NumArgs)
{
	if(m_Running)
		return false;
	Cleanup();
	m_ExitCode = 0;

#if defined(CONF_FAMILY_WINDOWS)
	WCHAR *pBuf = (WCHAR *)mem_alloc(3*COMMAND_SIZE*sizeof(WCHAR), 1);
	HANDLE InRead = 0, InWrite = 0, OutRead = 0, OutWrite = 0;
	SECURITY_ATTRIBUTES Inherit = {sizeof(Inherit), 0, TRUE};
	PROCESS_INFORMATION Info;
	mem_zero(&Info, sizeof(Info));
	bool Ok = BuildCommand(pProgram, ppArgs, NumArgs, pBuf, pBuf+COMMAND_SIZE, pBuf+2*COMMAND_SIZE, COMMAND_SIZE) &&
		CreatePipe(&InRead, &InWrite, &Inherit, 0) && CreatePipe(&OutRead, &OutWrite, &Inherit, 0) &&
		SetHandleInformation(InWrite, HANDLE_FLAG_INHERIT, 0) && SetHandleInformation(OutRead, HANDLE_FLAG_INHERIT, 0);
	if(Ok)
	{
		STARTUPINFOW Startup;
		mem_zero(&Startup, sizeof(Startup));
		Startup.cb = sizeof(Startup);
		Startup.dwFlags = STARTF_USESTDHANDLES;
		Startup.hStdInput = InRead;
		Startup.hStdOutput = OutWrite;
		Startup.hStdError = OutWrite;
		Ok = CreateProcessW(pBuf, pBuf+2*COMMAND_SIZE, 0, 0, TRUE, CREATE_NO_WINDOW|CREATE_SUSPENDED, 0, pBuf+COMMAND_SIZE, &Startup, &Info) != 0;
	}
	mem_free(pBuf);
	if(InRead)
		CloseHandle(InRead);
	if(OutWrite)
		CloseHandle(OutWrite);
	if(!Ok)
	{
		if(InWrite)
			CloseHandle(InWrite);
		if(OutRead)
			CloseHandle(OutRead);
		return false;
	}

	// Windows ends the program if this one crashes
	HANDLE Job = CreateJobObjectW(0, 0);
	if(Job)
	{
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION Limits;
		mem_zero(&Limits, sizeof(Limits));
		Limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject(Job, JobObjectExtendedLimitInformation, &Limits, sizeof(Limits));
		AssignProcessToJobObject(Job, Info.hProcess);
		m_Job = (intptr_t)Job;
	}
	ResumeThread(Info.hThread);
	CloseHandle(Info.hThread);
	m_Process = (intptr_t)Info.hProcess;
	m_Write = (intptr_t)InWrite;
	m_Reader.Open((intptr_t)OutRead);
#else
	int aIn[2], aOut[2];
	if(pipe(aIn) != 0)
		return false;
	if(pipe(aOut) != 0)
	{
		close(aIn[0]); close(aIn[1]);
		return false;
	}
	for(int i = 0; i < 2; i++)
	{
		fcntl(aIn[i], F_SETFD, FD_CLOEXEC);
		fcntl(aOut[i], F_SETFD, FD_CLOEXEC);
	}
	signal(SIGPIPE, SIG_IGN);
	pid_t Pid = fork();
	if(Pid == 0)
	{
		signal(SIGPIPE, SIG_DFL);
		dup2(aIn[0], 0);
		dup2(aOut[1], 1);
		ChildExec(pProgram, ppArgs, NumArgs);
	}
	close(aIn[0]);
	close(aOut[1]);
	if(Pid < 0)
	{
		close(aIn[1]); close(aOut[0]);
		return false;
	}
	m_Process = Pid;
	m_Write = aIn[1];
	m_Reader.Open(aOut[0]);
#endif
	m_Running = true;
	return true;
}

bool CAeProcess::Running()
{
	if(!m_Running)
		return false;
#if defined(CONF_FAMILY_WINDOWS)
	if(WaitForSingleObject((HANDLE)(intptr_t)m_Process, 0) == WAIT_TIMEOUT)
		return true;
	DWORD Code = 1;
	GetExitCodeProcess((HANDLE)(intptr_t)m_Process, &Code);
	m_ExitCode = (int)Code;
#else
	int Status = 0;
	pid_t Result = waitpid((pid_t)m_Process, &Status, WNOHANG);
	if(Result == 0)
		return true;
	m_ExitCode = Result > 0 && WIFEXITED(Status) ? WEXITSTATUS(Status) : 1;
#endif
	m_Running = false;
	RawClose(&m_Write);
	return false;
}

bool CAeProcess::WriteLine(const char *pLine)
{
	return m_Write != -1 && RawWriteLine(m_Write, pLine);
}

void CAeProcess::RequestStop()
{
	RawClose(&m_Write);
}

void CAeProcess::Cleanup()
{
	RawClose(&m_Write);
#if defined(CONF_FAMILY_WINDOWS)
	RawClose(&m_Job);
	RawClose(&m_Process);
#else
	m_Process = -1;
#endif
	m_Reader.Close();
}

void CAeProcess::Stop(int Milliseconds)
{
	RequestStop();
	for(int i = 0; i < Milliseconds && Running(); i += 10)
		thread_sleep(10);
	if(Running())
	{
#if defined(CONF_FAMILY_WINDOWS)
		TerminateProcess((HANDLE)(intptr_t)m_Process, 1);
		WaitForSingleObject((HANDLE)(intptr_t)m_Process, 2000);
#else
		kill((pid_t)m_Process, SIGKILL);
		waitpid((pid_t)m_Process, 0, 0);
#endif
		m_Running = false;
	}
	Cleanup();
}

bool CAeProcess::Launch(const char *pProgram, const char *const *ppArgs, int NumArgs)
{
#if defined(CONF_FAMILY_WINDOWS)
	WCHAR *pBuf = (WCHAR *)mem_alloc(3*COMMAND_SIZE*sizeof(WCHAR), 1);
	PROCESS_INFORMATION Info;
	STARTUPINFOW Startup;
	mem_zero(&Info, sizeof(Info));
	mem_zero(&Startup, sizeof(Startup));
	Startup.cb = sizeof(Startup);
	const bool Ok = BuildCommand(pProgram, ppArgs, NumArgs, pBuf, pBuf+COMMAND_SIZE, pBuf+2*COMMAND_SIZE, COMMAND_SIZE) &&
		CreateProcessW(pBuf, pBuf+2*COMMAND_SIZE, 0, 0, FALSE, 0, 0, pBuf+COMMAND_SIZE, &Startup, &Info);
	mem_free(pBuf);
	if(Ok)
	{
		AllowSetForegroundWindow(Info.dwProcessId);
		CloseHandle(Info.hThread);
		CloseHandle(Info.hProcess);
	}
	return Ok;
#else
	// the process in between lets init take care of the program
	pid_t Pid = fork();
	if(Pid == 0)
	{
		signal(SIGPIPE, SIG_DFL);
		setsid();
		if(fork() == 0)
			ChildExec(pProgram, ppArgs, NumArgs);
		_exit(0);
	}
	if(Pid < 0)
		return false;
	waitpid(Pid, 0, 0);
	return true;
#endif
}

//////////////////////////////////////////////////
// parent pipe
//////////////////////////////////////////////////
bool CAeParentPipe::Open()
{
#if defined(CONF_FAMILY_WINDOWS)
	HANDLE Self = GetCurrentProcess(), In, Out;
	if(!DuplicateHandle(Self, GetStdHandle(STD_INPUT_HANDLE), Self, &In, 0, FALSE, DUPLICATE_SAME_ACCESS))
		return false;
	if(!DuplicateHandle(Self, GetStdHandle(STD_OUTPUT_HANDLE), Self, &Out, 0, FALSE, DUPLICATE_SAME_ACCESS))
	{
		CloseHandle(In);
		return false;
	}
	// the log must not get into the pipe
	if(!freopen("NUL", "w", stdout) || !freopen("NUL", "w", stderr))
		return false;
	SetStdHandle(STD_OUTPUT_HANDLE, 0);
	SetStdHandle(STD_ERROR_HANDLE, 0);
	m_Write = (intptr_t)Out;
	m_Reader.Open((intptr_t)In);
#else
	int In = dup(0), Out = dup(1);
	if(In < 0 || Out < 0 || !freopen("/dev/null", "w", stdout))
		return false;
	m_Write = Out;
	m_Reader.Open(In);
#endif
	m_Open = true;
	return true;
}

void CAeParentPipe::WriteLine(const char *pLine)
{
	if(m_Open)
		RawWriteLine(m_Write, pLine);
}

//////////////////////////////////////////////////
// addresses
//////////////////////////////////////////////////
static void AddAddress(unsigned Ip, char (*paaAddresses)[32], int *pNum, int Max, int Kind)
{
	const int a = Ip>>24, b = (Ip>>16)&0xff;
	if(a == 127 || a == 0)
		return;
	// a cable without a router has 169.254.x.x: that's the LAN itself, so it's the first one
	const int This = a == 169 && b == 254 ? 0 : a == 10 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) ? 1 : 2;
	if(This != Kind || *pNum >= Max)
		return;
	char aBuf[32];
	str_format(aBuf, sizeof(aBuf), "%d.%d.%d.%d", a, b, (Ip>>8)&0xff, Ip&0xff);
	for(int i = 0; i < *pNum; i++)
		if(str_comp(paaAddresses[i], aBuf) == 0)
			return;
	str_copy(paaAddresses[(*pNum)++], aBuf, 32);
}

// the address which is used to reach other computers; connect() sends nothing with UDP
static unsigned RouteAddress()
{
	unsigned Address = 0;
	const int Socket = (int)socket(AF_INET, SOCK_DGRAM, 0);
	if(Socket < 0)
		return 0;
	struct sockaddr_in Addr;
	mem_zero(&Addr, sizeof(Addr));
	Addr.sin_family = AF_INET;
	Addr.sin_port = htons(9);
	Addr.sin_addr.s_addr = htonl(0xC6336401); // 198.51.100.1, reserved for documentation
	if(connect(Socket, (struct sockaddr *)&Addr, sizeof(Addr)) == 0)
	{
		struct sockaddr_in Local;
		mem_zero(&Local, sizeof(Local));
		socklen_t Size = sizeof(Local);
		if(getsockname(Socket, (struct sockaddr *)&Local, &Size) == 0)
			Address = ntohl(Local.sin_addr.s_addr);
	}
#if defined(CONF_FAMILY_WINDOWS)
	closesocket(Socket);
#else
	close(Socket);
#endif
	return Address;
}

int AeLocalAddresses(char (*paaAddresses)[32], int Max)
{
	int Num = 0;
	const unsigned Route = RouteAddress();
#if defined(CONF_FAMILY_WINDOWS)
	INTERFACE_INFO aInfos[64];
	DWORD Size = 0;
	const SOCKET Socket = socket(AF_INET, SOCK_DGRAM, 0);
	if(Socket == INVALID_SOCKET)
		return Num;
	if(WSAIoctl(Socket, SIO_GET_INTERFACE_LIST, 0, 0, aInfos, sizeof(aInfos), &Size, 0, 0) == 0)
	{
		for(int k = 0; k < 3; k++)
		{
			AddAddress(Route, paaAddresses, &Num, Max, k);
			for(unsigned i = 0; i < Size/sizeof(aInfos[0]); i++)
				if(aInfos[i].iiFlags&IFF_UP)
					AddAddress(ntohl(aInfos[i].iiAddress.AddressIn.sin_addr.s_addr), paaAddresses, &Num, Max, k);
		}
	}
	closesocket(Socket);
#else
	struct ifaddrs *pList = 0;
	if(getifaddrs(&pList) != 0)
		return Num;
	for(int k = 0; k < 3; k++)
	{
		AddAddress(Route, paaAddresses, &Num, Max, k);
		for(struct ifaddrs *p = pList; p; p = p->ifa_next)
			if(p->ifa_addr && p->ifa_addr->sa_family == AF_INET && p->ifa_flags&IFF_UP)
				AddAddress(ntohl(((struct sockaddr_in *)p->ifa_addr)->sin_addr.s_addr), paaAddresses, &Num, Max, k);
	}
	freeifaddrs(pList);
#endif
	return Num;
}
