import io, os
ROOT = r'D:\dx-mod'
def rd(p): return open(ROOT+'\\'+p,'rb').read().replace(b'\r\n',b'\n').decode('utf-8')
def wr(p,t): open(ROOT+'\\'+p,'wb').write(t.replace('\r\n','\n').replace('\n','\r\n').encode('utf-8'))
def sub(p,o,n,cnt=1):
    t=rd(p); assert t.count(o)==cnt,(p,t.count(o)); wr(p,t.replace(o,n)); print('patched',p)

# temporary: env var shortens the countdown for testing
sub('Source/ed3e/ending.cpp',
    'constexpr Uint32 CountdownLengthMs = 60 * 1000;',
    'Uint32 CountdownLengthMs = 60 * 1000; // TEMPORARY: overridable for tests')

sub('Source/ed3e/ending.cpp',
    '''	CountdownActive = true;
	CountdownStartedAt = SDL_GetTicks();''',
    '''	CountdownActive = true;
	CountdownStartedAt = SDL_GetTicks();
	// TEMPORARY test hook
	if (const char *testSeconds = std::getenv("ED3E_TEST_ENDING"); testSeconds != nullptr) {
		const int seconds = std::atoi(testSeconds);
		if (seconds > 0)
			CountdownLengthMs = static_cast<Uint32>(seconds) * 1000;
	}''')
sub('Source/ed3e/ending.cpp', '#include <string>', '#include <cstdlib>\n#include <string>')

# temporary: start the countdown at game start
sub('Source/diablo.cpp', '\tlua::GameStart();', '\tlua::GameStart();\n\tif (std::getenv("ED3E_TEST_ENDING") != nullptr) // TEMPORARY test hook\n\t\tEd3eStartEndingCountdown();')
print('done')
