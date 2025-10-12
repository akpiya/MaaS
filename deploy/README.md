Deploy MaaS in three easy steps:
1. Create a cloudformation stack using `infrastructure-stack.yaml`
2. Run `upload_packages.sh` which builds and uploads lambda code to S3
3. Create a cloudformation stack using `infrastructure-stack.yaml`

Perhaps one day `deploy.sh` will work as hoped and perform all three steps without intervention.