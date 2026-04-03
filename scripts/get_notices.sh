#!/bin/bash

GRAPHQL_URL="http://localhost:8080/graphql"

curl -s -H "content-type: application/json" -d '{
 "query": "{ notices { edges { node { input { index timestamp blockNumber } index payload } } } }" }' $GRAPHQL_URL | jq