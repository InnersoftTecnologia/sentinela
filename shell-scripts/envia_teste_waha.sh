curl -X POST http://chatfacil.net.br:3000/api/sendText \
  -H "Content-Type: application/json" \
  -H "X-API-Key: innersoft2025_waha_api_key_secure" \
  -d '{
    "chatId": "558791130207@c.us",
    "text": "Sua mensagem aqui",
    "session": "default",
    "linkPreview": false
  }'
