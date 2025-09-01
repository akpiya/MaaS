import React, { useState } from 'react';
import './App.css';
import FileUpload from './components/FileUpload';
import MeshViewer from './components/MeshViewer';

function App() {
  const [selectedFile, setSelectedFile] = useState<File | null>(null);

  const handleFileSelect = (file: File) => {
    setSelectedFile(file);
  };

  return (
    <div className="App">
      <header className="App-header">
        <h1>Meshing as a Service</h1>
        <p>Upload your .obj file to generate a volume mesh</p>
      </header>
      
      <main className="App-main">
        <div className="upload-section">
          <h2>Step 1: Upload Your Surface Mesh</h2>
          <FileUpload onFileSelect={handleFileSelect} />
        </div>
        
        {selectedFile && (
          <div className="viewer-section">
            <h2>Step 2: Preview Your Model</h2>
            <MeshViewer file={selectedFile} />
          </div>
        )}
      </main>
    </div>
  );
}

export default App;
