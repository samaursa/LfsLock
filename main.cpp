#include "GitLFSManager.h"
#include <iostream>
#include <exception>

int main()
{
	try
	{
		FGitLFSManager Manager;
		Manager.Run();
	}
	catch (const std::exception& Exception)
	{
		std::cerr << "Error: " << Exception.what() << std::endl;
		return 1;
	}
	catch (...)
	{
		std::cerr << "Unknown error occurred" << std::endl;
		return 1;
	}

	return 0;
}