# MACHINE UNLEARNING DAPP

## Running
We can run the dapp in two modes: Production or "No backend". In the production mode, the application runs inside Cartesi's deterministic machine, the Cartesi Machine (CM). However, when developing, it might be useful to run the application in the "no backend" mode. In this mode, the application runs on the Host machine, not CM. Witch is not only faster but also does not require rebuilding the app for every change made.


### Production Mode (DAPP inside Cartesi Machine)
``` shell
cartesi run
```

### No Backend Mode (DAPP running on Host Machine)

Run the cartesi node
``` shell
cartesi run --no-backend
```
Compile and run the backend
```
make
ROLLUP_HTTP_SERVER_URL="http://localhost:8080/host-runner" ./dapp
```


### Sending an Input

Count based unlearn 
``` shell
cartesi send generic --input  '{"data": "Heart", "auto": true, "tasks": ["-unl_cnt", 10]}'
```

### Outputs

Retrieve notices. This DApp generates notices with the model hash, keeping a history of the model.
```shell
./scripts/get_notices.sh
```