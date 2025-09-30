from flask import Flask, request, jsonify
from flask_cors import CORS
from datetime import datetime
import json

app = Flask(__name__)
CORS(app)  # Permite requisições do dashboard

# ========== ARMAZENAMENTO EM MEMÓRIA ==========
# Em produção, use banco de dados (MongoDB, PostgreSQL, etc.)
leituras = []
thresholds = {
    "temp_max": 28.0,
    "umid_min": 40.0,
    "luz_min": 300
}

# ========== ROTAS ==========

@app.route('/')
def home():
    return jsonify({
        "status": "API IoT Online",
        "endpoints": {
            "POST /api/leituras": "Recebe dados dos sensores",
            "GET /api/leituras": "Retorna últimas leituras",
            "GET /api/thresholds": "Retorna limites atuais",
            "PUT /api/thresholds": "Atualiza limites"
        }
    })

# POST: Recebe dados do ESP32
@app.route('/api/leituras', methods=['POST'])
def receber_leitura():
    try:
        dados = request.get_json()
        
        # Adiciona timestamp se não existir
        if 'timestamp' not in dados:
            dados['timestamp'] = datetime.now().isoformat()
        
        # Armazena leitura (limita a 100 últimas)
        leituras.append(dados)
        if len(leituras) > 100:
            leituras.pop(0)
        
        print(f"✅ Leitura recebida: Temp={dados.get('temperatura')}°C, "
              f"Umid={dados.get('umidade')}%, Luz={dados.get('luminosidade')}")
        
        return jsonify({
            "status": "sucesso",
            "mensagem": "Dados recebidos",
            "total_leituras": len(leituras)
        }), 201
        
    except Exception as e:
        return jsonify({"erro": str(e)}), 400

# GET: Retorna últimas leituras
@app.route('/api/leituras', methods=['GET'])
def obter_leituras():
    # Parâmetro opcional: limite de leituras
    limite = request.args.get('limite', default=20, type=int)
    
    return jsonify({
        "total": len(leituras),
        "leituras": leituras[-limite:]  # Últimas N leituras
    })

# GET: Retorna thresholds atuais
@app.route('/api/thresholds', methods=['GET'])
def obter_thresholds():
    return jsonify(thresholds)

# PUT: Atualiza thresholds (para ajuste remoto)
@app.route('/api/thresholds', methods=['PUT'])
def atualizar_thresholds():
    try:
        dados = request.get_json()
        
        if 'temp_max' in dados:
            thresholds['temp_max'] = float(dados['temp_max'])
        if 'umid_min' in dados:
            thresholds['umid_min'] = float(dados['umid_min'])
        if 'luz_min' in dados:
            thresholds['luz_min'] = int(dados['luz_min'])
        
        print(f"⚙️ Thresholds atualizados: {thresholds}")
        
        return jsonify({
            "status": "sucesso",
            "thresholds": thresholds
        })
        
    except Exception as e:
        return jsonify({"erro": str(e)}), 400

# DELETE: Limpa histórico (útil para testes)
@app.route('/api/leituras', methods=['DELETE'])
def limpar_leituras():
    leituras.clear()
    return jsonify({"status": "Histórico limpo"})

# ========== EXECUÇÃO ==========
if __name__ == '__main__':
    print("🚀 Iniciando API IoT...")
    print("📍 Acesse: http://localhost:5000")
    app.run(host='0.0.0.0', port=5000, debug=True)