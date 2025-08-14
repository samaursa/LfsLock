#include "GitLFSManager.h"
#include <iostream>
#include <exception>

int main(int argc, char* argv[])
{
	try
	{
		std::string RepoPath;

		// Parse command line arguments
		if (argc > 1)
		{
			RepoPath = argv[1];
			std::cout << "Using repository path: " << RepoPath << std::endl;
		}
		else
		{
			std::cout << "Using current directory as repository" << std::endl;
		}

		FGitLFSManager Manager(RepoPath);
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
