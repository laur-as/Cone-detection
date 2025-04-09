# 2025-group-01
# Drive-BY

## Overview
This project will create software to help in the creation of autonuomus vehicles and their systems.

## Setup Instructions

### Prerequisites
Before building this project, ensure you have the following tools installed:

- Git (version 2.x or later)
- C++ compiler (G++ 9+ or Clang 10+)
- CMake (version 3.2+)
- Docker (20.10+)

To do this easily, it is best to install a Linux distribution on your machine, using either or based on your hardware/preferences:
- [Windows Subsystem for Linux](https://learn.microsoft.com/en-us/windows/wsl/about)
- [Virtual Box](https://www.virtualbox.org/wiki/Downloads)
- [VMware](https://blogs.vmware.com/workstation/2024/05/vmware-workstation-pro-now-available-free-for-personal-use.html)
- any equivalent such as Hyper-V,Virtuozzo,QEMU,Multipass,etc.

#### NOTE: Of course, if you are already running a native Linux OS or have it installed as dual boot you do not NEED a VM for this.



After downlaoding the virtual machine and starting it, enter the follwoing commands:
```bash
sudo apt-get update
sudo apt-get upgrade
```
This will make sure your system is up-to-date.

Next, enter the following command to get most of the tools you need to build the software:
```bash
sudo apt-get update
sudo apt-get install build-essential cmake git
```

Finally to also get docker, run the following:
```bash
sudo curl -SL https://github.com/docker/compose/releases/download/v2.33.1/docker-compose-linux-`uname -m` -o /usr/local/bin/docker-compose
sudo chmod ugo+x /usr/local/bin/docker-compose
```

Now you should be good to go!

### Clone the Repository
To clone the repository using SSH (recommended):

```bash
# Make sure you have added your SSH key to your GitLab account
git clone git@git.chalmers.se:your-username/your-repo-name.git
cd your-repo-name
```

### Build Instructions
Follow these steps to build the project:

#### Method 1: Local Build

```bash
# Create an out-of-tree build directory to keep source tree clean
mkdir build
cd build

# Generate build system
cmake ..

# Compile the project
make

# Run tests
make test
```

#### Method 2: Docker Build (Recommended)
This method ensures consistency across development environments:

```bash
# Build the Docker image
docker build -t self-driving-project .

# Run the application with parameters
docker run self-driving-project [parameters]
```

### Running the Application
After building, you can run the application with:

```bash
# If built locally
./build/app-name [parameters]

# Or using Docker
docker run self-driving-project [parameters]
```

## Development Workflow

### Adding New Features

Our team follows a feature branch workflow for adding new features:

1. **Create a feature branch**: 
   ```bash
   git checkout -b feature/feature-name
   ```

2. **Development**:
   - Implement your feature in C++
   - Write appropriate unit tests using Catch2
   - Ensure code adheres to our style guidelines
   - Verify that your code compiles and tests pass both locally and in Docker

3. **Commit your changes**:
   - Follow our commit message template: Can be found [here](https://git.chalmers.se/courses/dit638/students/2025-group-01/-/wikis/Commit-Message-Template)

4. **Push your feature branch**:
   ```bash
   git push -u origin feature/feature-name
   ```

5. **Create a Merge Request (MR)**:
   - Open the GitLab repository in a browser
   - Create a new merge request for your branch
   - Assign reviewers (preferably have not worked on the feature)
   - Fill out the MR template with details about your feature

6. **Code Review Process**:
   - At least one team member must review and approve the MR
   - Address any feedback or requested changes
   - All CI/CD tests must pass before merging
   - Once approved, the MR can be merged

7. **After Merge**:
   - Delete the feature branch
   - Update your local master branch

### Fixing Unexpected Behavior (Bugfixes)

For fixing bugs or unexpected behavior:

1. **Create a bugfix branch**:
   ```bash
   git checkout -b fix/bug-description
   ```

2. **Development**:
   - Implement the fix
   - Add tests that verify the fix works
   - Ensure no regressions are introduced

3. **Commit your changes**:
   - Use the commit message template with a focus on what was fixed

4. **Push your bugfix branch**:
   ```bash
   git push -u origin fix/bug-description
   ```

5. **Create a Merge Request**:
   - Mark the MR as a bugfix
   - Reference the issue number if applicable
   - Assign reviewers

6. **Expedited Review**:
   - Bugfixes receive priority in code reviews
   - At least one approval is required before merging
   - All CI/CD tests must pass before merging

7. **After Merge**:
   - Delete the bugfix branch
   - Update documentation if necessary


## Commit Message Structure

Our team follows a structured commit message format to ensure clarity and consistency.
The format is defined and can be found in our repository Wiki page, [here](https://git.chalmers.se/courses/dit638/students/2025-group-01/-/wikis/Commit-Message-Template).

## Communication

- Primary communication through **Discord** for accessibility
- Regular meetings on **Monday, Wednesday, and Friday**, in person.
- 1-hour meetings with a 15-minute break
- Monday and Friday meetings can be online when necessary

## Code Review Guidelines

- Structured code review sessions take place on **Wednesdays, 10 AM - 12 PM**
- First hour: Review merged and pipeline-passed code
- Second hour: Pair programming to resolve backlog issues
- Experienced developers are paired with junior developers for mentorship
- All team members are expected to participate in code reviews

## Testing Standards

- All code must have corresponding unit tests
- We use Catch2 as our testing framework
- Tests should be organized in the `test/` directory
- Test coverage should aim for at least 80%
- All tests must pass for merge requests to be approved

### Pipeline badge
[![Pipeline status](https://git.chalmers.se/courses/dit638/students/2025-group-01/badges/main/pipeline.svg)](https://git.chalmers.se/courses/dit638/students/2025-group-01/-/pipelines)

### Link to failing test case in main
[Failed test on main](https://git.chalmers.se/courses/dit638/students/2025-group-01/-/pipelines/160452)

### Link to failing test case in different branch
[Failed test on different branch](https://git.chalmers.se/courses/dit638/students/2025-group-01/-/pipelines/160437)

### Link to Docker image on a new release
[Docker image on new release](https://git.chalmers.se/courses/dit638/students/2025-group-01/-/pipelines/160455)

### Link to Docker registry 
[Docker image](https://git.chalmers.se/courses/dit638/students/2025-group-01/container_registry)


## Docker Usage

Our project uses Docker for consistent build environments and deployments:

1. Base image is Ubuntu 24.04
2. Multi-stage build process separates build dependencies from runtime
3. CI/CD pipeline uses the same Docker environment for testing
4. Release artifacts are Docker images that can be deployed directly

## LLM Usage Guidelines

When using LLMs for development:

1. Define the purpose and audience of LLM-generated content
2. Restrict access to authorized individuals
3. Maintain traceability of all LLM interactions
4. Document LLM usage in the project Google Drive
5. Regular check-ins to confirm adherence to intended purposes

## License

This project is licensed under the [LICENSE NAME] - see the [LICENSE](LICENSE) file for details.
