# Running devcontainers without vscode

Install the devcontainer CLI from [here](https://github.com/devcontainers/cli).

From the top-level directory, run this to build/start the OpenFlap Dev container:

```shell
devcontainer up --workspace-folder . --config .devcontainer/openflap-dev/devcontainer.json
```

To open a shell in the running container, you can run:

```shell
devcontainer exec --workspace-folder . bash
```
